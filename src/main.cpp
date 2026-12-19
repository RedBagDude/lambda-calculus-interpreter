#include "../include/AST.h"
#include "../include/Evaluator.h"
#include "../include/Lexer.h"
#include "../include/Parser.h"
#include "../include/Token.h"
#include "../include/preprocessor.h"

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

/**
 * Loads, preprocesses, parses, and evaluates one lambda-language source file.
 */
int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "uso: " << argv[0] << " <archivo.lb>\n";
        return 1;
    }

    std::ifstream file(argv[1]);
    if (!file) {
        std::cerr << "error: no se pudo abrir '" << argv[1] << "'\n";
        return 1;
    }

    std::stringstream sourceBuffer;
    sourceBuffer << file.rdbuf();
    std::string sourceText = sourceBuffer.str();

    std::vector<SourceLocation> sourceLines;
    try {
        sourceText = Preprocessor().process(sourceText, argv[1], &sourceLines);
    } catch (const std::exception& error) {
        std::cerr << "Preprocessor error: " << error.what() << '\n';
        return 1;
    }

    std::vector<Token> tokens;
    try {
        tokens = lexer::tokenize(sourceText, sourceLines);
    } catch (const std::exception& error) {
        std::cerr << "Lexical error: " << error.what() << '\n';
        return 1;
    }

    Program program;
    try {
        Parser parser(tokens);
        program = parser.parseProgram();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }

    try {
        Evaluator evaluator(program);
        const Term result = evaluator.run();
        (void)result;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }

    return 0;
}
