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

/** Ensures parser failures identify the definition without printing coordinates. */
bool parserReportsDefinitionWithoutCoordinates() {
    try {
        Parser parser(lexer::tokenize("\nmain = ;"));
        parser.parseProgram();
    } catch (const std::exception& error) {
        const std::string message = error.what();
        return message.find("Syntax error:") == 0 &&
               message.find("expected an expression") != std::string::npos &&
               message.find("at definition main.") != std::string::npos &&
               message.find("line ") == std::string::npos &&
               message.find("column ") == std::string::npos;
    }
    return false;
}

/** Ensures runtime failures identify the macro containing the invalid reference. */
bool evaluatorReportsMacroDefinitionWithoutCoordinates() {
    Parser parser(lexer::tokenize("$broken = $missing;\nmain = $broken;"));
    const Program program = parser.parseProgram();

    try {
        Evaluator evaluator(program);
        evaluator.run();
    } catch (const std::exception& error) {
        const std::string message = error.what();
        return message.find("Evaluation error:") == 0 &&
               message.find("undefined macro '$missing'") != std::string::npos &&
               message.find("at definition $broken.") != std::string::npos &&
               message.find("line ") == std::string::npos &&
               message.find("column ") == std::string::npos;
    }
    return false;
}

/** Ensures preprocessing preserves macro attribution without exposing source paths. */
bool evaluatorReportsMacroDefinitionFromHeader() {
    const auto suffix = std::chrono::steady_clock::now().time_since_epoch().count();
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path() / ("lambda-diagnostics-" + std::to_string(suffix));
    std::filesystem::create_directories(directory);
    const std::filesystem::path headerPath = directory / "macros.lbh";
    {
        std::ofstream header(headerPath);
        header << "$broken = $missing;\n";
    }

    std::vector<SourceLocation> sourceLines;
    const std::string expanded = Preprocessor().process("insert \"macros.lbh\";\nmain = $broken;",
                                                        directory / "program.lb", &sourceLines);
    const Program program = Parser(lexer::tokenize(expanded, sourceLines)).parseProgram();
    bool hasExpectedDefinition = false;
    try {
        Evaluator evaluator(program);
        evaluator.run();
    } catch (const std::exception& error) {
        const std::string message = error.what();
        hasExpectedDefinition = message.find("at definition $broken.") != std::string::npos &&
                                message.find("line ") == std::string::npos &&
                                message.find("column ") == std::string::npos;
    }

    std::filesystem::remove_all(directory);
    return hasExpectedDefinition;
}

} // namespace

/** Runs diagnostic regression tests for parser, evaluator, and preprocessor paths. */
int main() {
    if (!parserReportsDefinitionWithoutCoordinates()) {
        std::cerr << "Parser diagnostic did not identify its definition without coordinates.\n";
        return 1;
    }
    if (!evaluatorReportsMacroDefinitionWithoutCoordinates()) {
        std::cerr << "Evaluator diagnostic did not identify the failing macro definition.\n";
        return 1;
    }
    if (!evaluatorReportsMacroDefinitionFromHeader()) {
        std::cerr << "Evaluator diagnostic did not identify the failing header definition.\n";
        return 1;
    }
    std::cout << "Diagnostic tests passed\n";
    return 0;
}
