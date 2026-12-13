#include "../include/Lexer.h"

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
            if(position >= input.length()) return Token(TokenType::END_OF_FILE, "");

            //Ignore blank spaces
            if(position < input.length() && std::isspace(static_cast<unsigned char>(input[position]))) {
                position++;
                return get_next_token(input, position);
            }

            //Skip comments
            while(true) {
                auto skipped = skip_comment(input, position);
                if(skipped.has_value()) return skipped.value();
                
                if (!(((input[position] == '-' && input[position+1] == '-') || (input[position] == '/' && input[position+1] == '*'))
                    && position + 1 < input.length())) break;
            }

            //Ignore blank spaces
            if(position < input.length() && std::isspace(static_cast<unsigned char>(input[position]))) {
                position++;
                return get_next_token(input, position);
            }

            //EOF
            if(position >= input.length()) return Token(TokenType::END_OF_FILE, "");

            //Identifiers
            if(islower(static_cast<unsigned char>(input[position])))
                return Token(TokenType::IDENTIFIER, get_identifier(input, position));

            //Numbers
            if(isdigit(static_cast<unsigned char>(input[position])))
                return Token(TokenType::NUMBER, get_number(input, position));
            
            //Macro or IO with no valid identifier after the prefix
            if(input[position] == '$' || input[position] == '@') {
                char prefix = input[position++];

                if(position < input.length() && islower(static_cast<unsigned char>(input[position]))) 
                    return Token(prefix == '$' ? TokenType::MACRO : TokenType::IO, get_identifier(input, position));
                
                return Token(TokenType::UNKNOWN, std::string(1, prefix) + get_identifier(input, position));
                
            }

            //EOF
            if(position >= input.length()) return Token(TokenType::END_OF_FILE, "");

            switch (input[position++]) {
                case 'L':
                    return Token(TokenType::LAMBDA);
                case '(':
                    return Token(TokenType::LPAREN);
                case ')':
                    return Token(TokenType::RPAREN);
                case '.':
                    return Token(TokenType::DOT);
                case '=':
                    return Token(TokenType::ASSIGN);
                case ';':
                    return Token(TokenType::SEMICOLON);
                case ',':
                    return Token(TokenType::COMMA);
                default:
                    return Token(TokenType::UNKNOWN, std::string(1, input[position - 1]));   
            }
        }
    }
    
    std::vector<Token> tokenize(const std::string& input) {

        /**
         * Function for tokenizing the input string, returning a vector of tokens
         */
        
        std::vector<Token> tokens;
        size_t position = 0;

        Token actual = detail::get_next_token(input, position);
        tokens.push_back(actual);

        while(actual.type != TokenType::END_OF_FILE) {
            actual = detail::get_next_token(input, position);
            tokens.push_back(actual);
        }
        
        return tokens;
    }
}