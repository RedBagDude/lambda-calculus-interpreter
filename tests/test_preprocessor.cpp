#include "../include/Lexer.h"
#include "../include/Parser.h"
#include "../include/preprocessor.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

/** Writes a complete text file for preprocessor integration tests. */
void writeFile(const std::filesystem::path& path, const std::string& contents) {
    std::ofstream file(path);
    file << contents;
}

/** Returns whether preprocessing rejects the supplied source. */
bool throwsProcessError(const Preprocessor& processor, const std::string& source,
                        const std::filesystem::path& sourcePath) {
    try {
        processor.process(source, sourcePath);
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

} // namespace

/** Exercises direct, nested, shared, and invalid header inclusion. */
int main() {
    const auto uniqueSuffix = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::filesystem::path directory = std::filesystem::temp_directory_path() /
                                            ("lambda-preprocessor-" + std::to_string(uniqueSuffix));
    std::filesystem::create_directories(directory);

    const std::filesystem::path sourcePath = directory / "program.lb";
    const std::filesystem::path headerPath = directory / "macros.lbh";
    const std::filesystem::path nestedDirectory = directory / "nested";
    std::filesystem::create_directories(nestedDirectory);
    writeFile(headerPath, "$identity = Lx.x;");

    const Preprocessor processor;
    const std::string expanded =
        processor.process("insert \"macros.lbh\";\nmain = $identity;", sourcePath);
    if (expanded != "$identity = Lx.x;\nmain = $identity;") {
        std::cerr << "FAIL: macro header was not inserted correctly\n";
        std::filesystem::remove_all(directory);
        return 1;
    }

    Parser parser(lexer::tokenize(expanded));
    const Program program = parser.parseProgram();
    if (program.definitions.size() != 2 || !program.definitions.front().isMacro) {
        std::cerr << "FAIL: expanded source did not parse with its macro definition\n";
        std::filesystem::remove_all(directory);
        return 1;
    }

    writeFile(nestedDirectory / "inner.lbh", "$inner = Lx.x;");
    writeFile(headerPath, "insert \"nested/inner.lbh\";\n$outer = $inner;");
    const std::string nestedExpanded =
        processor.process("insert \"macros.lbh\";\nmain = $outer;", sourcePath);
    if (nestedExpanded != "$inner = Lx.x;\n$outer = $inner;\nmain = $outer;") {
        std::cerr << "FAIL: nested lambda header was not expanded relative to its parent\n";
        std::filesystem::remove_all(directory);
        return 1;
    }

    writeFile(directory / "shared.lbh", "$shared = Lx.x;");
    writeFile(directory / "first.lbh", "insert \"shared.lbh\";\n$first = $shared;");
    writeFile(nestedDirectory / "second.lbh", "insert \"../shared.lbh\";\n$second = $shared;");
    const std::string sharedExpanded = processor.process(
        "insert \"first.lbh\";\ninsert \"nested/second.lbh\";\nmain = $shared;", sourcePath);
    if (sharedExpanded !=
        "$shared = Lx.x;\n$first = $shared;\n$second = $shared;\nmain = $shared;") {
        std::cerr << "FAIL: shared lambda header was inserted more than once\n";
        std::filesystem::remove_all(directory);
        return 1;
    }

    writeFile(headerPath, "insert \"nested/cycle.lbh\";\n$outer = 1;");
    writeFile(nestedDirectory / "cycle.lbh", "insert \"../macros.lbh\";\n$inner = 1;");
    if (!throwsProcessError(processor, "insert \"macros.lbh\";\nmain = 1;", sourcePath)) {
        std::cerr << "FAIL: recursive lambda header inclusion was not rejected\n";
        std::filesystem::remove_all(directory);
        return 1;
    }

    if (!throwsProcessError(processor, "insert \"macros.lb\";\nmain = 1;", sourcePath)) {
        std::cerr << "FAIL: non-.lbh insert was accepted\n";
        std::filesystem::remove_all(directory);
        return 1;
    }

    writeFile(headerPath, "main = 1;");
    if (!throwsProcessError(processor, "insert \"macros.lbh\";\nmain = 1;", sourcePath)) {
        std::cerr << "FAIL: header containing main was accepted\n";
        std::filesystem::remove_all(directory);
        return 1;
    }

    if (!throwsProcessError(processor, "insert \"macros.lbh\"\nmain = 1;", sourcePath)) {
        std::cerr << "FAIL: malformed insert directive was accepted\n";
        std::filesystem::remove_all(directory);
        return 1;
    }

    std::filesystem::remove_all(directory);
    std::cout << "Preprocessor tests passed\n";
    return 0;
}
