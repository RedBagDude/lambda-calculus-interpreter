#include "../include/Evaluator.h"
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

bool parser_reports_definition_and_location() {
    try {
        Parser parser(Lexer::tokenize("\nmain = ;"));
        parser.parseProgram();
    } catch (const std::exception& error) {
        const std::string message = error.what();
        return message.find("definition 'main'") != std::string::npos
            && message.find("line 2, column 8") != std::string::npos
            && message.find("expected an expression") != std::string::npos;
    }
    return false;
}

bool evaluator_reports_macro_definition_and_location() {
    Parser parser(Lexer::tokenize("$broken = $missing;\nmain = $broken;"));
    const Program program = parser.parseProgram();

    try {
        Evaluator evaluator(program);
        evaluator.run();
    } catch (const std::exception& error) {
        const std::string message = error.what();
        return message.find("definition '$broken'") != std::string::npos
            && message.find("line 1, column 11") != std::string::npos
            && message.find("undefined macro '$missing'") != std::string::npos;
    }
    return false;
}

bool evaluator_reports_original_header_location() {
    const auto suffix = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path() / ("lambda-diagnostics-" + std::to_string(suffix));
    std::filesystem::create_directories(directory);
    const std::filesystem::path header_path = directory / "macros.lbh";
    {
        std::ofstream header(header_path);
        header << "$broken = $missing;\n";
    }

    std::vector<SourceLocation> source_lines;
    const std::string expanded = preprocessor().process(
        "insert \"macros.lbh\";\nmain = $broken;", directory / "program.lb", &source_lines);
    const Program program = Parser(Lexer::tokenize(expanded, source_lines)).parseProgram();
    bool has_expected_location = false;
    try {
        Evaluator evaluator(program);
        evaluator.run();
    } catch (const std::exception& error) {
        const std::string message = error.what();
        has_expected_location = message.find("definition '$broken'") != std::string::npos
            && message.find(header_path.string()) != std::string::npos
            && message.find("line 1, column 11") != std::string::npos;
    }

    std::filesystem::remove_all(directory);
    return has_expected_location;
}

}

int main() {
    if (!parser_reports_definition_and_location()) {
        std::cerr << "Parser diagnostic did not include its definition, line, and column.\n";
        return 1;
    }
    if (!evaluator_reports_macro_definition_and_location()) {
        std::cerr << "Evaluator diagnostic did not identify the failing macro definition and location.\n";
        return 1;
    }
    if (!evaluator_reports_original_header_location()) {
        std::cerr << "Evaluator diagnostic did not preserve the original lambda header location.\n";
        return 1;
    }
    std::cout << "Diagnostic tests passed\n";
    return 0;
}
