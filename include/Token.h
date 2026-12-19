#pragma once

#include <cstddef>
#include <string>
#include <utility>

/**
 * Identifies the lexical categories accepted by the source-language lexer.
 */
enum class TokenType {
    Lambda,     ///< The `L` lambda-abstraction marker.
    Dot,        ///< Separates a lambda parameter from its body.
    LeftParen,  ///< Opens a grouped expression or IO argument list.
    RightParen, ///< Closes a grouped expression or IO argument list.
    Identifier, ///< Names a variable or executable definition.
    EndOfFile,  ///< Marks the end of the token stream.
    Assign,     ///< Separates a definition name from its expression.
    Macro,      ///< Names a macro, including its `$` prefix in source.
    Io,         ///< Names an IO operation, including its `@` prefix in source.
    Semicolon,  ///< Terminates a definition.
    Number,     ///< A decimal integer literal.
    String,     ///< A quoted string literal.
    Unknown,    ///< A character sequence not recognized by the lexer.
    Comma       ///< Separates IO arguments.
};

/**
 * Stores a token's type, decoded value, and source position.
 */
struct Token {
    TokenType type;         ///< The lexical category.
    std::string value;      ///< The token payload, without syntactic prefixes.
    std::size_t line;       ///< The 1-based source line.
    std::size_t column;     ///< The 1-based source column.
    std::size_t offset;     ///< The byte offset in the tokenized source.
    std::string sourceName; ///< The source file, if supplied by preprocessing.

    /**
     * Creates a token and optionally records its source position.
     */
    Token(TokenType type, const std::string& value = "", std::size_t line = 0,
          std::size_t column = 0, std::size_t offset = 0, std::string sourceName = "")
        : type(type), value(value), line(line), column(column), offset(offset),
          sourceName(std::move(sourceName)) {}
};

/**
 * Returns the stable diagnostic name for a token type.
 */
inline std::string tokenTypeToString(TokenType tokenType) {
    switch (tokenType) {
    case TokenType::Lambda:
        return "LAMBDA";
    case TokenType::Dot:
        return "DOT";
    case TokenType::LeftParen:
        return "LPAREN";
    case TokenType::RightParen:
        return "RPAREN";
    case TokenType::Identifier:
        return "IDENTIFIER";
    case TokenType::EndOfFile:
        return "END_OF_FILE";
    case TokenType::Assign:
        return "ASSIGN";
    case TokenType::Macro:
        return "MACRO";
    case TokenType::Io:
        return "IO";
    case TokenType::Semicolon:
        return "SEMICOLON";
    case TokenType::Number:
        return "NUMBER";
    case TokenType::String:
        return "STRING";
    case TokenType::Unknown:
        return "UNKNOWN";
    case TokenType::Comma:
        return "COMMA";
    }
    return "UNKNOWN";
}
