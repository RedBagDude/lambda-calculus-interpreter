#include "Token.h"
#include "Lexer.h"
#include <string>
#include <vector>

class Lexer {
private:
    std::string input;
    size_t position;
    std::vector<Token> tokens;

    std::string get_next_sequence( bool is_digit ) {
        /**
         * Function for consuming a straight sequence of digits or alphanumeric(plus _) depending on the 
         * bool being passed as a parameter (as long it doesn't reach the end of the file)
         * True = Only digits
         * False = Alphanumeric + '_' 
         */

        std::string sequence = "";
        while( position < input.length() && (is_digit ? isdigit(input[position]) : (isalnum(input[position]) || input[position] == '_') ) )
            sequence += input[position++];

        return sequence;
    }

    Token get_next_token() {

        /**
         * Funcion that returns a token while 
         * consuming the characters corresponding to it 
         */

        
        
        //Ignores the blank space
        while (position < input.length() && std::isspace(static_cast<unsigned char>(input[position]))
            && input[position] != '\n') position++;

        //Verify if it's end of file |1|
        if (position >= input.length()) return Token(TokenType::END_OF_FILE, "");
        
        //Multiline and single line comments with -...- 
        if (input[position] == '-') {
            position++;
            while ( input[position++] != '-' && position < input.length() );
        }

        //Identifiers
        if(islower(input[position]))
            return Token(TokenType::IDENTIFIER, get_next_sequence(false));

        //Numbers
        if(isdigit(input[position]))
            return Token(TokenType::NUMBER, get_next_sequence(true));
        
        //Macro
        if(input[position++] == '$')
            return Token(TokenType::MACRO, get_next_sequence(false));

        //IO
        if(input[position++] == '@')
            return Token(TokenType::IO, get_next_sequence(false));

        //Verify if it's end of file |2|
        if (position >= input.length()) return Token(TokenType::END_OF_FILE, "");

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
                return Token(TokenType::UNKNOWN);   
        }
        
        
    }
    

public:
    Lexer(): input(""), position(0) {}
    
    std::vector<Token> tokenize(std::string) {
        
        Token actual = get_next_token();
        tokens.push_back(actual);

        while(actual.type != TokenType::END_OF_FILE) {
            actual = get_next_token();
            tokens.push_back(actual);
        }

        return tokens;
    }
};