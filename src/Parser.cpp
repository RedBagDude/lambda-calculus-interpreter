#include "../include/Token.h" 
#include "../include/Parser.h"
#include "../include/AST.h"
#include <stdexcept>
#include <string>
#include <vector>
#include <memory>

//---------------------------------------------
// Utility functions for constructing AST nodes
//---------------------------------------------

Token Parser::peek() const {
    if (current < tokens.size()) return tokens[current];
    return Token(TokenType::END_OF_FILE, "");
}

Token Parser::advance() {
    if (current < tokens.size()) return tokens[current++];
    return Token(TokenType::END_OF_FILE, "");
}

bool Parser::check(TokenType type) const{
    return peek().type == type;
}

Token Parser::expect(TokenType type, const std::string& what) {
    if (check(type)) return advance();
    throw std::runtime_error("Unexpected token at definition "+std::to_string(current_definition)+": "+ peek().value + ". Expected: " + what);
}

bool Parser::startsAtom() const {
    return check(TokenType::IDENTIFIER) || check(TokenType::NUMBER) || check(TokenType::IO)
        || check(TokenType::MACRO)      || check(TokenType::LPAREN);
}

//---------------------------------------------
// Parsing functions for different AST nodes
//---------------------------------------------

Term Parser::parseAtom() {
    if (check(TokenType::IDENTIFIER)) {
        std::string name = advance().value;
        return makeVariable(name);
    } else if (check(TokenType::NUMBER)) {
        int value = std::stoi(advance().value);
        return makeNumber(value);
    } else if (check(TokenType::MACRO)) {
        std::string name = advance().value;
        return makeMacro(name);
    } else if (check(TokenType::LPAREN)) {
        advance();
        Term inner = parseTerm();
        expect(TokenType::RPAREN, "closing parenthesis");
        return inner;
    } else if (check(TokenType::IO)) {
        return parseIO();
    } else throw std::runtime_error("Expected an atom, but got: " + peek().value);
}

Term Parser::parseApplication() {
    Term left = parseAtom();
    while (startsAtom()) {
        Term right = parseAtom();
        left = makeApplication(left, right);
    }
    return left;
}

Term Parser::parseLambda() {
    expect(TokenType::LAMBDA, "lambda symbol");
    std::string parameter = expect(TokenType::IDENTIFIER, "parameter name").value;
    expect(TokenType::DOT, "dot after parameter");
    Term body = parseTerm();
    return makeLambda(parameter, body);
}

Term Parser::parseTerm() {
    if (check(TokenType::LAMBDA)) return parseLambda();
    return parseApplication();
}

Term Parser::parseIO() {
    std::string functionName = expect(TokenType::IO, "IO function").value;
    std::shared_ptr<Term> argument;

    expect(TokenType::LPAREN, "opening parenthesis for IO argument");

    if (!check(TokenType::RPAREN)) argument = std::make_shared<Term>(parseTerm());
    else argument = nullptr; 

    expect(TokenType::RPAREN, "closing parenthesis for IO argument");

    return makeIO(functionName, argument);
}

Definition Parser::parseDefinition() {
    try {
        std::string name;
        bool is_macro = false;

        if (check(TokenType::MACRO)) {
            is_macro = true;
            name = advance().value;
        } 
        else name = expect(TokenType::IDENTIFIER, "definition name").value;

        expect(TokenType::ASSIGN, "assignment operator");
        Term term = parseTerm();
        expect(TokenType::SEMICOLON, "semicolon at the end of definition");
        
        current_definition++;

        return makeDefinition(name, term, is_macro);

    } catch (const std::exception& e) {
        throw std::runtime_error("ParseDefinition: " + std::string(e.what()));
    }
}

Program Parser::parseProgram() {
    Program program;
    while (!check(TokenType::END_OF_FILE)) {
        program.definitions.push_back(parseDefinition());
    }
    return program;
}