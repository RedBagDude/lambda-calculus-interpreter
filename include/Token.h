#pragma once

#include <cstddef>
#include <string>
#include <utility>

enum class TokenType {
    LAMBDA,
    DOT,
    LPAREN,
    RPAREN,
    IDENTIFIER,
    END_OF_FILE,
    ASSIGN,
    MACRO,
    IO,
    SEMICOLON,
    NUMBER,
    STRING,
    UNKNOWN,
    COMMA
};

struct Token {
    TokenType type;
    std::string value;
    std::size_t line;
    std::size_t column;
    std::size_t offset;
    std::string source_name;

    Token(TokenType type, const std::string& value = "", std::size_t line = 0,
          std::size_t column = 0, std::size_t offset = 0, std::string source_name = "")
        : type(type), value(value), line(line), column(column), offset(offset),
          source_name(std::move(source_name)) {}
};

inline std::string tokentype_to_string(TokenType tt) {
    switch (tt) {

    case TokenType::LAMBDA:
        return "LAMBDA";

    case TokenType::DOT:
        return "DOT";

    case TokenType::LPAREN:
        return "LPAREN";

    case TokenType::RPAREN:
        return "RPAREN";

    case TokenType::IDENTIFIER:
        return "IDENTIFIER";

    case TokenType::END_OF_FILE:
        return "END_OF_FILE";

    case TokenType::ASSIGN:
        return "ASSIGN";

    case TokenType::MACRO:
        return "MACRO";

    case TokenType::IO:
        return "IO";

    case TokenType::SEMICOLON:
        return "SEMICOLON";

    case TokenType::NUMBER:
        return "NUMBER";

    case TokenType::STRING:
        return "STRING";

    case TokenType::UNKNOWN:
        return "UNKNOWN";
    
    case TokenType::COMMA:
        return "COMMA";

    }
    return "UNKNOWN";
}