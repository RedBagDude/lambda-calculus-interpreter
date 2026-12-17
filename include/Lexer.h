#pragma once

#include "Token.h"
#include "SourceLocation.h"

#include <string>
#include <vector>
#include <optional>


namespace Lexer {

    namespace detail {
        std::string get_number(const std::string& input, size_t& position);
        std::string get_identifier(const std::string& input, size_t& position);
        std::optional<Token> skip_comment(const std::string& input, size_t& position);

        Token get_next_token( const std::string& input, size_t& position);
    }
    std::vector<Token> tokenize(const std::string& input);
    std::vector<Token> tokenize(const std::string& input,
                                const std::vector<SourceLocation>& line_locations);
};