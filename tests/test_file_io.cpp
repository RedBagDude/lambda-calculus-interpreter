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

std::string church_list(const std::string& bytes) {
    std::string list = "$nil";
    for (auto byte = bytes.rbegin(); byte != bytes.rend(); ++byte) {
        list = "$cons " + std::to_string(static_cast<unsigned char>(*byte)) + " (" + list + ")";
    }
    return list;
}

std::string path_expression(const std::filesystem::path& path) {
    return church_list(path.string());
}

std::string quoted_path(const std::filesystem::path& path) {
    std::string literal = "\"";
    for (const char character : path.string()) {
        if (character == '\\' || character == '"') literal.push_back('\\');
        literal.push_back(character);
    }
    return literal + "\"";
}

Term run_program(const std::string& source) {
    Parser parser(Lexer::tokenize(source));
    Evaluator evaluator(parser.parseProgram());
    return evaluator.run();
}

std::string read_bytes(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return std::string(
        (std::istreambuf_iterator<char>(file)),
        std::istreambuf_iterator<char>()
    );
}

}

int main() {
    const std::vector<Token> escaped_path_tokens =
        Lexer::tokenize(R"(@readFile("a \"b\\c");)");
    if (escaped_path_tokens.size() < 3 || escaped_path_tokens[2].type != TokenType::STRING
        || escaped_path_tokens[2].value != "a \"b\\c") {
        std::cerr << "The lexer did not decode escaped quotes and backslashes in a path literal.\n";
        return 1;
    }

    const auto suffix = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path() / ("lambda-file-io-" + std::to_string(suffix));
    std::filesystem::create_directories(directory);

    const std::filesystem::path input_path = directory / "input with spaces.bin";
    const std::filesystem::path empty_input_path = directory / "empty.bin";
    const std::filesystem::path output_path = directory / "output.bin";
    const std::string contents("A\0\xFF", 3);
    {
        std::ofstream file(input_path, std::ios::binary);
        file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
    }
    std::ofstream(empty_input_path, std::ios::binary);

    const std::string definitions =
        "$nil = Lc.Ln.n;\n"
        "$cons = Lhead.Ltail.Lc.Ln.c head (tail c n);\n"
        "$input = " + path_expression(input_path) + ";\n"
        "$empty_input = " + path_expression(empty_input_path) + ";\n"
        "$output = " + path_expression(output_path) + ";\n"
        "$bytes = " + church_list(contents) + ";\n";

    try {
        const Term expected_list = run_program(definitions + "main = $bytes;");
        const Term written_list = run_program(
            definitions + "main = @writeFile($output, $bytes);");
        if (!(written_list == expected_list) || read_bytes(output_path) != contents) {
            std::cerr << "writeFile did not write or return the supplied byte list.\n";
            std::filesystem::remove_all(directory);
            return 1;
        }

        const Term empty_list = run_program(definitions + "main = $nil;");
        const Term read_empty = run_program(definitions + "main = @readFile($empty_input);");
        const Term write_empty = run_program(definitions + "main = @writeFile($output, $nil);");
        if (!(read_empty == empty_list) || !(write_empty == empty_list)
            || !read_bytes(output_path).empty()) {
            std::cerr << "File IO did not preserve empty-list behavior or truncate the output file.\n";
            std::filesystem::remove_all(directory);
            return 1;
        }

        const Term read_list = run_program(definitions + "main = @readFile($input);");
        if (!(read_list == expected_list)) {
            std::cerr << "readFile did not return the file as a byte list without a continuation.\n";
            std::filesystem::remove_all(directory);
            return 1;
        }

        const Term quoted_read = run_program(
            definitions + "main = @readFile(" + quoted_path(input_path) + ");");
        if (!(quoted_read == expected_list)) {
            std::cerr << "readFile did not accept a quoted path literal.\n";
            std::filesystem::remove_all(directory);
            return 1;
        }

        const Term continuation_result = run_program(
            definitions + "main = @writeFile($output, $bytes, Lwritten.Lx.Ly.x);");
        if (termToString(continuation_result) != "Lx.Ly.x") {
            std::cerr << "writeFile did not return its continuation's result.\n";
            std::filesystem::remove_all(directory);
            return 1;
        }

        const Term quoted_write = run_program(
            definitions + "main = @writeFile(" + quoted_path(output_path)
            + ", $bytes, Lwritten.Lx.Ly.x);");
        if (termToString(quoted_write) != "Lx.Ly.x" || read_bytes(output_path) != contents) {
            std::cerr << "writeFile did not accept a quoted path literal.\n";
            std::filesystem::remove_all(directory);
            return 1;
        }

        const Term read_result = run_program(
            definitions
            + "main = @readFile($input, Lread."
              "@writeFile($output, read, Lwritten.Lx.Ly.x));");
        if (termToString(read_result) != "Lx.Ly.x" || read_bytes(output_path) != contents) {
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
