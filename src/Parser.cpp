#include "../include/Parser.h"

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
        if (name == current_definition_name) {
            throw std::runtime_error("Macro self-reference is not allowed in pure lambda calculus: " + name);
        }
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
    std::shared_ptr<Term> continuation;
    int args_num = 0;

    expect(TokenType::LPAREN, "opening parenthesis for IO argument");

    if(check(TokenType::COMMA)) 
        throw std::runtime_error("Expected an argument, but got: COMMA");
    
    if(check(TokenType::RPAREN)) {
        advance();
        argument = nullptr;
        continuation = nullptr;
        return makeIO(functionName, argument, continuation, args_num);
    }

    argument = std::make_shared<Term>(parseTerm());

    if(check(TokenType::COMMA)) advance();

    if(check(TokenType::RPAREN)) {
        advance();
        continuation = nullptr;
        return makeIO(functionName, argument, continuation, args_num);
    }

    continuation = std::make_shared<Term>(parseTerm());

    expect(TokenType::RPAREN, "closing parenthesis for IO argument");

    return makeIO(functionName, argument, continuation, args_num);
}

Definition Parser::parseDefinition() {
    try {
        bool is_macro = false;

        if (check(TokenType::MACRO)) {
            is_macro = true;
            current_definition_name = advance().value;
        } 
        else current_definition_name = expect(TokenType::IDENTIFIER, "definition name").value;

        expect(TokenType::ASSIGN, "assignment operator");
        Term term = parseTerm();
        expect(TokenType::SEMICOLON, "semicolon at the end of definition");
        
        current_definition++;

        return makeDefinition(current_definition_name, term, is_macro);

    } catch (const std::exception& e) {
        throw std::runtime_error(std::string(e.what()) + "\n");
    }
}

Program Parser::parseProgram() {
    Program program;
    while (!check(TokenType::END_OF_FILE)) {
        program.definitions.push_back(parseDefinition());
    }
    return program;
}