#pragma once

#include "Token.h"
#include "AST.h"

#include <stdexcept>
#include <cstddef>
#include <string>
#include <vector>
#include <memory>

class Parser {
private:
    std::vector<Token> tokens;
    std::vector<std::string> binders;
    size_t current;
    std::string current_definition_name;
    std::string current_definition_label;

    Token peek() const;
    Token advance();
    bool check(TokenType type) const;
    Token expect(TokenType type, const std::string& what);
    SourceLocation location(const Token& token) const;
    [[noreturn]] void fail(const Token& token, const std::string& message) const;
    bool startsAtom() const;

    Term parseAtom();
    Term parseApplication();
    Term parseLambda();
    Term parseTerm();
    Term parseIO();
    Definition parseDefinition();

public:
    Parser(const std::vector<Token>& tokens) : tokens(tokens), current(0) {}
    Program parseProgram();
};