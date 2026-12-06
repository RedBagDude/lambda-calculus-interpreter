#include "Token.h"
#include "Lexer.h"
#include <string>
#include <vector>
#include <optional>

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

        std::optional<Token> skip( const std::string& input, size_t& position ) {

            /**
             * Function for skipping blank spaces and comments (single line and multiline) in the input string
             * It returns an optional token, which is empty if it has skipped a blank space or comment,
             *  or a token if it has reached the end of the file
             */

            //EOF
            if(position >= input.length()) return Token(TokenType::END_OF_FILE, "");
            
            //Ignores the blank space
            while (position < input.length() && std::isspace(static_cast<unsigned char>(input[position]))
                && input[position] != '\n') position++;

            //EOF
            if(position >= input.length()) return Token(TokenType::END_OF_FILE, "");

            //Multiline and single line comments with -...- 
            if (input[position] == '-') {
                position++;
                while ( position < input.length() && input[position] != '-' ) position++;
                if(position < input.length()) position++;
            }

            //EOF
            if(position >= input.length()) return Token(TokenType::END_OF_FILE, "");

            return std::nullopt;
        }


        Token find_token(const std::string& input, size_t& position) {

            /**
             * Function for finding the next token in the input string
             */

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
                default:
                    return Token(TokenType::UNKNOWN, std::string(1, input[position - 1]));   
            }
        }

        Token get_next_token( const std::string& input, size_t& position) {

            /**
             * Function for getting the next token in the input string skipping blank spaces and comments
             */

            auto skipped = skip(input, position);
            if(skipped.has_value()) return skipped.value();
            
            return find_token(input, position);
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