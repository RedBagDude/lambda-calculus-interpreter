#include "../include/Lexer.h"

#include <algorithm>

namespace Lexer {

    namespace detail {

        std::string get_number( const std::string& input, size_t& position) {
            /**
             * Function for consuming a straight sequence of digits
             */
            auto start = position;
            while( position < input.length() && isdigit(static_cast<unsigned char>(input[position])) ) 
                position++;

            return input.substr(start, position - start);
        }

        std::string get_identifier( const std::string& input, size_t& position) {
            /**
             * Function for consuming a straight sequence of alphanumeric characters and underscores
             */

            auto start = position;
            while( position < input.length() && (isalnum(static_cast<unsigned char>(input[position])) || input[position] == '_') ) 
                position++;

            return input.substr(start, position - start);
        }

        std::optional<Token> skip_comment( const std::string& input, size_t& position ) { 
            /**
             * Function for skipping comments in the input string
             * It returns an optional token, which is empty if it has skipped a comment,
             *  or a token if it has reached the end of the file
             */

            //EOF
            if(position >= input.length()) return Token(TokenType::END_OF_FILE, "");

            //Single line comments with --
            if ( position + 1 < input.length() && input[position] == '-' && input[position+1] == '-' ) {
                while ( position < input.length() && input[position] != '\n' ) position++;
                if(position < input.length()) position++;
            }

            //EOF
            if(position >= input.length()) return Token(TokenType::END_OF_FILE, "");

            //Multiline comments with /**/
            if ( position + 1 < input.length() && input[position] == '/' && input[position+1] == '*' ) {
                position += 2;
                while ( position + 1 < input.length() && !(input[position] == '*' && input[position+1] == '/') ) position++;
                if(position + 1 < input.length()) position+=2;
            }

            //EOF
            if(position >= input.length()) return Token(TokenType::END_OF_FILE, "");

            return std::nullopt;
        }


        Token get_next_token(const std::string& input, size_t& position) {
            /**
             * Function for getting the next token in the input string
             */

            //EOF
            if(position >= input.length()) return Token(TokenType::END_OF_FILE, "", 0, 0, position);

            //Ignore blank spaces
            if(position < input.length() && std::isspace(static_cast<unsigned char>(input[position]))) {
                position++;
                return get_next_token(input, position);
            }

            //Skip comments
            while(true) {
                auto skipped = skip_comment(input, position);
                if(skipped.has_value())
                    return Token(TokenType::END_OF_FILE, "", 0, 0, position);
                
                if (position + 1 >= input.length()
                    || !((input[position] == '-' && input[position + 1] == '-')
                        || (input[position] == '/' && input[position + 1] == '*'))) {
                    break;
                }
            }

            //Ignore blank spaces
            if(position < input.length() && std::isspace(static_cast<unsigned char>(input[position]))) {
                position++;
                return get_next_token(input, position);
            }

            //EOF
            if(position >= input.length()) return Token(TokenType::END_OF_FILE, "", 0, 0, position);

            const size_t token_start = position;
            const auto make_token = [token_start](TokenType type, const std::string& value = "") {
                return Token(type, value, 0, 0, token_start);
            };

            //Identifiers
            if(islower(static_cast<unsigned char>(input[position])))
                return make_token(TokenType::IDENTIFIER, get_identifier(input, position));

            //Numbers
            if(isdigit(static_cast<unsigned char>(input[position])))
                return make_token(TokenType::NUMBER, get_number(input, position));
            
            //Macro or IO with no valid identifier after the prefix
            if(input[position] == '$' || input[position] == '@') {
                char prefix = input[position++];

                if(position < input.length() && islower(static_cast<unsigned char>(input[position]))) 
                    return make_token(prefix == '$' ? TokenType::MACRO : TokenType::IO,
                                      get_identifier(input, position));
                
                return make_token(TokenType::UNKNOWN, std::string(1, prefix) + get_identifier(input, position));
                
            }

            if (input[position] == '"') {
                ++position;
                std::string value;
                while (position < input.length()) {
                    const char character = input[position++];
                    if (character == '"') return make_token(TokenType::STRING, value);
                    if (character == '\n' || character == '\r') {
                        return make_token(TokenType::UNKNOWN, "newline in string literal");
                    }
                    if (character != '\\') {
                        value.push_back(character);
                        continue;
                    }

                    if (position >= input.length()) {
                        return make_token(TokenType::UNKNOWN, "unterminated escape in string literal");
                    }
                    const char escaped = input[position++];
                    switch (escaped) {
                        case '"': value.push_back('"'); break;
                        case '\\': value.push_back('\\'); break;
                        case 'n': value.push_back('\n'); break;
                        case 'r': value.push_back('\r'); break;
                        case 't': value.push_back('\t'); break;
                        case '0': value.push_back('\0'); break;
                        default:
                            return make_token(
                                TokenType::UNKNOWN,
                                std::string("invalid string escape sequence '\\") + escaped + "'."
                            );
                    }
                }
                return make_token(TokenType::UNKNOWN, "unterminated string literal");
            }

            //EOF
            if(position >= input.length()) return Token(TokenType::END_OF_FILE, "");

            switch (input[position++]) {
                case 'L':
                    return make_token(TokenType::LAMBDA);
                case '(':
                    return make_token(TokenType::LPAREN);
                case ')':
                    return make_token(TokenType::RPAREN);
                case '.':
                    return make_token(TokenType::DOT);
                case '=':
                    return make_token(TokenType::ASSIGN);
                case ';':
                    return make_token(TokenType::SEMICOLON);
                case ',':
                    return make_token(TokenType::COMMA);
                default:
                    return make_token(TokenType::UNKNOWN, std::string(1, input[position - 1]));
            }
        }
    }
    
    std::vector<Token> tokenize(const std::string& input) {
        return tokenize(input, {});
    }

    std::vector<Token> tokenize(const std::string& input,
                                const std::vector<SourceLocation>& line_locations) {

        /**
         * Function for tokenizing the input string, returning a vector of tokens
         */
        
        std::vector<Token> tokens;
        size_t position = 0;

        Token actual = detail::get_next_token(input, position);
        std::vector<size_t> line_starts{0};
        for (size_t i = 0; i < input.size(); ++i) {
            if (input[i] == '\n') line_starts.push_back(i + 1);
        }

        const auto assign_location = [&line_starts, &line_locations](Token& token) {
            const auto line_start = std::upper_bound(line_starts.begin(), line_starts.end(), token.offset);
            const size_t line_index = static_cast<size_t>(line_start - line_starts.begin() - 1);
            token.line = line_index + 1;
            token.column = token.offset - line_starts[line_index] + 1;
            if (line_index < line_locations.size() && line_locations[line_index].valid()) {
                const SourceLocation& origin = line_locations[line_index];
                token.line = origin.line;
                token.column += origin.column - 1;
                token.source_name = origin.source_name;
            }
        };
        assign_location(actual);
        tokens.push_back(actual);

        while(actual.type != TokenType::END_OF_FILE) {
            actual = detail::get_next_token(input, position);
            assign_location(actual);
            tokens.push_back(actual);
        }
        
        return tokens;
    }
}