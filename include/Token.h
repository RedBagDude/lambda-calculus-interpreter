#pragma once
#include <string>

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
    UNKNOWN,
    COMMA
};

struct Token {
    TokenType type;
    std::string value;

    Token(TokenType type, const std::string& value = "") : type(type), value(value) {}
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

    case TokenType::UNKNOWN:
        return "UNKNOWN";
    
    case TokenType::COMMA:
        return "COMMA";

    }
    return "UNKNOWN";
}