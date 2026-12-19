#pragma once

#include "AST.h"
#include "Token.h"

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

/**
 * Parses the token stream into a program containing lambda-calculus terms.
 */
class Parser {
  private:
    std::vector<Token> tokens;          ///< Tokens being parsed.
    std::vector<std::string> binders;   ///< Active lambda parameters.
    std::size_t currentTokenIndex;      ///< Index of the next token.
    std::string currentDefinitionName;  ///< Unprefixed name used for recursion checks.
    std::string currentDefinitionLabel; ///< Display name, including `$` for macros.

    /** Returns the current token without consuming it. */
    Token peek() const;

    /** Consumes and returns the current token. */
    Token advance();

    /** Checks whether the current token has the requested type. */
    bool check(TokenType type) const;

    /** Requires a token of the requested type or raises a syntax diagnostic. */
    Token expect(TokenType type, const std::string& what);

    /** Associates a token with the enclosing definition. */
    SourceLocation location(const Token& token) const;

    /** Raises a syntax diagnostic for the current definition. */
    [[noreturn]] void fail(const Token& token, const std::string& message) const;

    /** Reports whether the current token can begin an application atom. */
    bool startsAtom() const;

    /** Parses one variable, literal, IO expression, or grouped expression. */
    Term parseAtom();

    /** Parses left-associative function application. */
    Term parseApplication();

    /** Parses a lambda abstraction and scopes its parameter. */
    Term parseLambda();

    /** Parses a complete expression. */
    Term parseTerm();

    /** Parses an IO operation and its optional arguments. */
    Term parseIo();

    /** Parses one macro or executable definition. */
    Definition parseDefinition();

  public:
    /** Creates a parser over an existing token sequence. */
    explicit Parser(const std::vector<Token>& tokens) : tokens(tokens), currentTokenIndex(0) {}

    /** Parses all definitions until the end-of-file token. */
    Program parseProgram();
};