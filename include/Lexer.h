#pragma once

#include <string>
#include <vector>
#include "Token.h"

class Lexer {
private:
    std::string input;
    size_t position;
    std::vector<Token> tokens;

    Token getNextToken();

    char peek();
    char expect();
    char consume();
    bool check();

public:
    Lexer(): input(""), position(0) {}
    std::vector<Token> tokenize(std::string);
};