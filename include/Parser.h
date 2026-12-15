#pragma once

#include "Token.h"
#include "AST.h"

#include <stdexcept>
#include <string>
#include <vector>
#include <memory>

class Parser {
private:
    std::vector<Token> tokens;
    std::vector<std::string> binders;
    size_t current;
    size_t current_definition;
    std::string current_definition_name;

    Token peek() const;
    Token advance();
    bool check(TokenType type) const;
    Token expect(TokenType type, const std::string& what);
    bool startsAtom() const;

    Term parseAtom();
    Term parseApplication();
    Term parseLambda();
    Term parseTerm();
    Term parseIO();
    Definition parseDefinition();

public:
    Parser(const std::vector<Token>& tokens) : tokens(tokens), current(0), current_definition(1) {}
    Program parseProgram();
};