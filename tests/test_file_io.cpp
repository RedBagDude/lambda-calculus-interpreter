#include "../include/Evaluator.h"
#include "../include/Lexer.h"
#include "../include/Parser.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {

/** Builds a source expression for a list of byte-valued Church numerals. */
std::string churchListExpression(const std::string& bytes) {
    std::string list = "$nil";
    for (auto byte = bytes.rbegin(); byte != bytes.rend(); ++byte) {
        list = "$cons " + std::to_string(static_cast<unsigned char>(*byte)) + " (" + list + ")";
    }
    return list;
}

/** Encodes a filesystem path as a Church list expression. */
std::string pathExpression(const std::filesystem::path& path) {
    return churchListExpression(path.string());
}

/** Escapes a filesystem path for use as a quoted source-language string. */
std::string quotedPath(const std::filesystem::path& path) {
    std::string literal = "\"";
    for (const char character : path.string()) {
        if (character == '\\' || character == '"')
            literal.push_back('\\');
        literal.push_back(character);
    }
    return literal + "\"";
}

/** Parses and evaluates a complete source program. */
Term runProgram(const std::string& source) {
    Parser parser(lexer::tokenize(source));
    Evaluator evaluator(parser.parseProgram());
    return evaluator.run();
}

/** Reads a file as binary data for exact byte comparisons. */
std::string readBytes(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

} // namespace

/** Exercises binary file IO, quoted paths, and continuation behavior. */
int main() {
    const std::vector<Token> escapedPathTokens = lexer::tokenize(R"(@readFile("a \"b\\c");)");
    if (escapedPathTokens.size() < 3 || escapedPathTokens[2].type != TokenType::String ||
        escapedPathTokens[2].value != "a \"b\\c") {
        std::cerr << "The lexer did not decode escaped quotes and backslashes in a path literal.\n";
        return 1;
    }

    const auto uniqueSuffix = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path() / ("lambda-file-io-" + std::to_string(uniqueSuffix));
    std::filesystem::create_directories(directory);

    const std::filesystem::path inputPath = directory / "input with spaces.bin";
    const std::filesystem::path emptyInputPath = directory / "empty.bin";
    const std::filesystem::path outputPath = directory / "output.bin";
    const std::string contents("A\0\xFF", 3);
    {
        std::ofstream file(inputPath, std::ios::binary);
        file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
    }
    std::ofstream(emptyInputPath, std::ios::binary);

    const std::string definitions = "$nil = Lc.Ln.n;\n"
                                    "$cons = Lhead.Ltail.Lc.Ln.c head (tail c n);\n"
                                    "$input = " +
                                    pathExpression(inputPath) +
                                    ";\n"
                                    "$emptyInput = " +
                                    pathExpression(emptyInputPath) +
                                    ";\n"
                                    "$output = " +
                                    pathExpression(outputPath) +
                                    ";\n"
                                    "$bytes = " +
                                    churchListExpression(contents) + ";\n";

    try {
        const Term expectedList = runProgram(definitions + "main = $bytes;");
        const Term writtenList = runProgram(definitions + "main = @writeFile($output, $bytes);");
        if (!(writtenList == expectedList) || readBytes(outputPath) != contents) {
            std::cerr << "writeFile did not write or return the supplied byte list.\n";
            std::filesystem::remove_all(directory);
            return 1;
        }

        const Term emptyList = runProgram(definitions + "main = $nil;");
        const Term readEmpty = runProgram(definitions + "main = @readFile($emptyInput);");
        const Term writeEmpty = runProgram(definitions + "main = @writeFile($output, $nil);");
        if (!(readEmpty == emptyList) || !(writeEmpty == emptyList) ||
            !readBytes(outputPath).empty()) {
            std::cerr
                << "File IO did not preserve empty-list behavior or truncate the output file.\n";
            std::filesystem::remove_all(directory);
            return 1;
        }

        const Term readList = runProgram(definitions + "main = @readFile($input);");
        if (!(readList == expectedList)) {
            std::cerr
                << "readFile did not return the file as a byte list without a continuation.\n";
            std::filesystem::remove_all(directory);
            return 1;
        }

        const Term quotedRead =
            runProgram(definitions + "main = @readFile(" + quotedPath(inputPath) + ");");
        if (!(quotedRead == expectedList)) {
            std::cerr << "readFile did not accept a quoted path literal.\n";
            std::filesystem::remove_all(directory);
            return 1;
        }

        const Term continuationResult =
            runProgram(definitions + "main = @writeFile($output, $bytes, Lwritten.Lx.Ly.x);");
        if (termToString(continuationResult) != "Lx.Ly.x") {
            std::cerr << "writeFile did not return its continuation's result.\n";
            std::filesystem::remove_all(directory);
            return 1;
        }

        const Term quotedWrite =
            runProgram(definitions + "main = @writeFile(" + quotedPath(outputPath) +
                       ", $bytes, Lwritten.Lx.Ly.x);");
        if (termToString(quotedWrite) != "Lx.Ly.x" || readBytes(outputPath) != contents) {
            std::cerr << "writeFile did not accept a quoted path literal.\n";
            std::filesystem::remove_all(directory);
            return 1;
        }

        const Term readResult =
            runProgram(definitions + "main = @readFile($input, Lread."
                                     "@writeFile($output, read, Lwritten.Lx.Ly.x));");
        if (termToString(readResult) != "Lx.Ly.x" || readBytes(outputPath) != contents) {
            std::cerr << "readFile did not return the file as a byte list to its continuation.\n";
            std::filesystem::remove_all(directory);
            return 1;
        }
    } catch (const std::exception& error) {
        std::cerr << "Unexpected file IO error: " << error.what() << '\n';
        std::filesystem::remove_all(directory);
        return 1;
    }

    std::filesystem::remove_all(directory);
    std::cout << "File IO tests passed\n";
    return 0;
}
