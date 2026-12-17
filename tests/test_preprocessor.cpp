#include "../include/preprocessor.h"
#include "../include/Lexer.h"
#include "../include/Parser.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

void write_file(const std::filesystem::path& path, const std::string& contents) {
    std::ofstream file(path);
    file << contents;
}

bool throws_process_error(const preprocessor& processor, const std::string& source,
                          const std::filesystem::path& source_path) {
    try {
        processor.process(source, source_path);
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

}

int main() {
    const auto unique_suffix = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path() / ("lambda-preprocessor-" + std::to_string(unique_suffix));
    std::filesystem::create_directories(directory);

    const std::filesystem::path source_path = directory / "program.lb";
    const std::filesystem::path header_path = directory / "macros.lbh";
    const std::filesystem::path nested_directory = directory / "nested";
    std::filesystem::create_directories(nested_directory);
    write_file(header_path, "$identity = Lx.x;");

    const preprocessor processor;
    const std::string expanded = processor.process(
        "insert \"macros.lbh\";\nmain = $identity;", source_path);
    if (expanded != "$identity = Lx.x;\nmain = $identity;") {
        std::cerr << "FAIL: macro header was not inserted correctly\n";
        std::filesystem::remove_all(directory);
        return 1;
    }

    Parser parser(Lexer::tokenize(expanded));
    const Program program = parser.parseProgram();
    if (program.definitions.size() != 2 || !program.definitions.front().isMacro) {
        std::cerr << "FAIL: expanded source did not parse with its macro definition\n";
        std::filesystem::remove_all(directory);
        return 1;
    }

    write_file(nested_directory / "inner.lbh", "$inner = Lx.x;");
    write_file(header_path, "insert \"nested/inner.lbh\";\n$outer = $inner;");
    const std::string nested_expanded = processor.process(
        "insert \"macros.lbh\";\nmain = $outer;", source_path);
    if (nested_expanded != "$inner = Lx.x;\n$outer = $inner;\nmain = $outer;") {
        std::cerr << "FAIL: nested lambda header was not expanded relative to its parent\n";
        std::filesystem::remove_all(directory);
        return 1;
    }

    write_file(directory / "shared.lbh", "$shared = Lx.x;");
    write_file(directory / "first.lbh", "insert \"shared.lbh\";\n$first = $shared;");
    write_file(nested_directory / "second.lbh", "insert \"../shared.lbh\";\n$second = $shared;");
    const std::string shared_expanded = processor.process(
        "insert \"first.lbh\";\ninsert \"nested/second.lbh\";\nmain = $shared;", source_path);
    if (shared_expanded != "$shared = Lx.x;\n$first = $shared;\n$second = $shared;\nmain = $shared;") {
        std::cerr << "FAIL: shared lambda header was inserted more than once\n";
        std::filesystem::remove_all(directory);
        return 1;
    }

    write_file(header_path, "insert \"nested/cycle.lbh\";\n$outer = 1;");
    write_file(nested_directory / "cycle.lbh", "insert \"../macros.lbh\";\n$inner = 1;");
    if (!throws_process_error(processor, "insert \"macros.lbh\";\nmain = 1;", source_path)) {
        std::cerr << "FAIL: recursive lambda header inclusion was not rejected\n";
        std::filesystem::remove_all(directory);
        return 1;
    }

    if (!throws_process_error(processor, "insert \"macros.lb\";\nmain = 1;", source_path)) {
        std::cerr << "FAIL: non-.lbh insert was accepted\n";
        std::filesystem::remove_all(directory);
        return 1;
    }

    write_file(header_path, "main = 1;");
    if (!throws_process_error(processor, "insert \"macros.lbh\";\nmain = 1;", source_path)) {
        std::cerr << "FAIL: header containing main was accepted\n";
        std::filesystem::remove_all(directory);
        return 1;
    }

    if (!throws_process_error(processor, "insert \"macros.lbh\"\nmain = 1;", source_path)) {
        std::cerr << "FAIL: malformed insert directive was accepted\n";
        std::filesystem::remove_all(directory);
        return 1;
    }

    std::filesystem::remove_all(directory);
    std::cout << "Preprocessor tests passed\n";
    return 0;
}
