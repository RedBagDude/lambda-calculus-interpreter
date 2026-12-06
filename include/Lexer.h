#pragma once

#include <string>
#include "Token.h"


namespace Lexer {

    std::string get_number(const std::string& input, size_t& position);
    std::string get_identifier(const std::string& input, size_t& position);

    std::optional<Token> skip(const std::string& input, size_t& position);
    Token find_token(const std::string& input, size_t& position);

    Token get_next_token( const std::string& input, size_t& position);
    std::vector<Token> tokenize(const std::string& input);
};