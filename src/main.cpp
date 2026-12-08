// ============================================================
// src/main.cpp
// ============================================================
#include "../include/Token.h"
#include "../include/Lexer.h"
#include "../include/Parser.h"
#include "../include/Evaluator.h"
#include "../include/AST.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <variant>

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
    std::stringstream buf;
    buf << file.rdbuf();
    std::string src = buf.str();

    std::vector<Token> tokens;
    try {
        tokens = Lexer::tokenize(src);
    } catch (const std::exception& e) {
        std::cerr << "error léxico: " << e.what() << "\n";
        return 1;
    }

    Program prog;
    try {
        Parser p(tokens);
        prog = p.parseProgram();
    } catch (const std::exception& e) {
        std::cerr << "error de sintaxis: " << e.what() << "\n";
        return 1;
    }

    try {
        Evaluator ev(prog);
        Term result = ev.run();
    } catch (const std::exception& e) {
        std::cerr << "[debug] excepción en run(): " << e.what() << "\n";
        std::cerr << "error de evaluación: " << e.what() << "\n";
        return 1;
    }

    return 0;
}