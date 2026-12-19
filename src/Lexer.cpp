#include "../include/Lexer.h"

#include <algorithm>
#include <cctype>

namespace lexer {
namespace detail {

/** Consumes a consecutive sequence of decimal digits. */
std::string getNumber(const std::string& input, std::size_t& position) {
    const std::size_t start = position;
    while (position < input.length() && std::isdigit(static_cast<unsigned char>(input[position]))) {
        ++position;
    }
    return input.substr(start, position - start);
}

/** Consumes a consecutive identifier made of letters, digits, or underscores. */
std::string getIdentifier(const std::string& input, std::size_t& position) {
    const std::size_t start = position;
    while (position < input.length() &&
           (std::isalnum(static_cast<unsigned char>(input[position])) || input[position] == '_')) {
        ++position;
    }
    return input.substr(start, position - start);
}

/**
 * Skips a comment at the current position; an EOF token signals that the
 * comment consumed the rest of the input.
 */
std::optional<Token> skipComment(const std::string& input, std::size_t& position) {
    if (position >= input.length()) {
        return Token(TokenType::EndOfFile, "");
    }

    if (position + 1 < input.length() && input[position] == '-' && input[position + 1] == '-') {
        while (position < input.length() && input[position] != '\n') {
            ++position;
        }
        if (position < input.length()) {
            ++position;
        }
    }

    if (position >= input.length()) {
        return Token(TokenType::EndOfFile, "");
    }

    if (position + 1 < input.length() && input[position] == '/' && input[position + 1] == '*') {
        position += 2;
        while (position + 1 < input.length() &&
               !(input[position] == '*' && input[position + 1] == '/')) {
            ++position;
        }
        if (position + 1 < input.length()) {
            position += 2;
        }
    }

    if (position >= input.length()) {
        return Token(TokenType::EndOfFile, "");
    }
    return std::nullopt;
}

/** Reads the next token and advances the shared input position. */
Token getNextToken(const std::string& input, std::size_t& position) {
    if (position >= input.length()) {
        return Token(TokenType::EndOfFile, "", 0, 0, position);
    }

    if (std::isspace(static_cast<unsigned char>(input[position]))) {
        ++position;
        return getNextToken(input, position);
    }

    while (true) {
        const auto skipped = skipComment(input, position);
        if (skipped.has_value()) {
            return Token(TokenType::EndOfFile, "", 0, 0, position);
        }
        if (position + 1 >= input.length() ||
            !((input[position] == '-' && input[position + 1] == '-') ||
              (input[position] == '/' && input[position + 1] == '*'))) {
            break;
        }
    }

    if (position < input.length() && std::isspace(static_cast<unsigned char>(input[position]))) {
        ++position;
        return getNextToken(input, position);
    }

    if (position >= input.length()) {
        return Token(TokenType::EndOfFile, "", 0, 0, position);
    }

    const std::size_t tokenStart = position;
    const auto makeToken = [tokenStart](TokenType type, const std::string& value = "") {
        return Token(type, value, 0, 0, tokenStart);
    };

    if (std::islower(static_cast<unsigned char>(input[position]))) {
        return makeToken(TokenType::Identifier, getIdentifier(input, position));
    }
    if (std::isdigit(static_cast<unsigned char>(input[position]))) {
        return makeToken(TokenType::Number, getNumber(input, position));
    }

    if (input[position] == '$' || input[position] == '@') {
        const char prefix = input[position++];
        if (position < input.length() &&
            std::islower(static_cast<unsigned char>(input[position]))) {
            return makeToken(prefix == '$' ? TokenType::Macro : TokenType::Io,
                             getIdentifier(input, position));
        }
        return makeToken(TokenType::Unknown,
                         std::string(1, prefix) + getIdentifier(input, position));
    }

    if (input[position] == '"') {
        ++position;
        std::string value;
        while (position < input.length()) {
            const char character = input[position++];
            if (character == '"') {
                return makeToken(TokenType::String, value);
            }
            if (character == '\n' || character == '\r') {
                return makeToken(TokenType::Unknown, "newline in string literal");
            }
            if (character != '\\') {
                value.push_back(character);
                continue;
            }

            if (position >= input.length()) {
                return makeToken(TokenType::Unknown, "unterminated escape in string literal");
            }
            const char escaped = input[position++];
            switch (escaped) {
            case '"':
                value.push_back('"');
                break;
            case '\\':
                value.push_back('\\');
                break;
            case 'n':
                value.push_back('\n');
                break;
            case 'r':
                value.push_back('\r');
                break;
            case 't':
                value.push_back('\t');
                break;
            case '0':
                value.push_back('\0');
                break;
            default:
                return makeToken(TokenType::Unknown,
                                 std::string("invalid string escape sequence '\\") + escaped +
                                     "'.");
            }
        }
        return makeToken(TokenType::Unknown, "unterminated string literal");
    }

    switch (input[position++]) {
    case 'L':
        return makeToken(TokenType::Lambda);
    case '(':
        return makeToken(TokenType::LeftParen);
    case ')':
        return makeToken(TokenType::RightParen);
    case '.':
        return makeToken(TokenType::Dot);
    case '=':
        return makeToken(TokenType::Assign);
    case ';':
        return makeToken(TokenType::Semicolon);
    case ',':
        return makeToken(TokenType::Comma);
    default:
        return makeToken(TokenType::Unknown, std::string(1, input[position - 1]));
    }
}

} // namespace detail

/** Tokenizes source text and assigns positions based on the text itself. */
std::vector<Token> tokenize(const std::string& input) {
    return tokenize(input, {});
}

/**
 * Tokenizes expanded source and maps generated lines to their original sources.
 */
std::vector<Token> tokenize(const std::string& input,
                            const std::vector<SourceLocation>& lineLocations) {
    std::vector<Token> tokens;
    std::size_t position = 0;
    Token currentToken = detail::getNextToken(input, position);

    std::vector<std::size_t> lineStarts{0};
    for (std::size_t index = 0; index < input.size(); ++index) {
        if (input[index] == '\n') {
            lineStarts.push_back(index + 1);
        }
    }

    const auto assignLocation = [&lineStarts, &lineLocations](Token& token) {
        const auto lineStart = std::upper_bound(lineStarts.begin(), lineStarts.end(), token.offset);
        const std::size_t lineIndex = static_cast<std::size_t>(lineStart - lineStarts.begin() - 1);
        token.line = lineIndex + 1;
        token.column = token.offset - lineStarts[lineIndex] + 1;
        if (lineIndex < lineLocations.size() && lineLocations[lineIndex].valid()) {
            const SourceLocation& origin = lineLocations[lineIndex];
            token.line = origin.line;
            token.column += origin.column - 1;
            token.sourceName = origin.sourceName;
        }
    };

    assignLocation(currentToken);
    tokens.push_back(currentToken);
    while (currentToken.type != TokenType::EndOfFile) {
        currentToken = detail::getNextToken(input, position);
        assignLocation(currentToken);
        tokens.push_back(currentToken);
    }
    return tokens;
}
} // namespace lexer
