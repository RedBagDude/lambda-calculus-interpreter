#include "../include/Parser.h"

#include <sstream>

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

bool Parser::check(TokenType type) const {
    return peek().type == type;
}

SourceLocation Parser::location(const Token& token) const {
    return SourceLocation{token.line, token.column, current_definition_label, token.source_name};
}

void Parser::fail(const Token& token, const std::string& message) const {
    std::ostringstream error;
    error << "Syntax error";
    if (!current_definition_label.empty()) {
        error << " in definition '" << current_definition_label << "'";
    } else {
        error << " while reading a definition";
    }
    if (!token.source_name.empty()) {
        error << " in '" << token.source_name << "'";
    }

    if (token.line != 0 && token.column != 0) {
        error << " at line " << token.line << ", column " << token.column;
    } else {
        error << " at an unknown source location";
    }
    error << ": " << message;
    throw std::runtime_error(error.str());
}

Token Parser::expect(TokenType type, const std::string& what) {
    if (check(type)) return advance();

    const Token actual = peek();
    std::string description = tokentype_to_string(actual.type);
    if (!actual.value.empty()) description += " '" + actual.value + "'";
    fail(actual, "expected " + what + ", but found " + description + ".");
}

bool Parser::startsAtom() const {
    return check(TokenType::IDENTIFIER) || check(TokenType::NUMBER) || check(TokenType::IO)
        || check(TokenType::MACRO) || check(TokenType::LPAREN);
}

//---------------------------------------------
// Parsing functions for different AST nodes
//---------------------------------------------

Term Parser::parseAtom() {
    const Token atom = peek();
    if (check(TokenType::IDENTIFIER)) {
        const std::string name = advance().value;
        for (int i = static_cast<int>(binders.size()) - 1; i >= 0; --i) {
            if (binders[i] == name) {
                Term term = makeBoundVar(static_cast<int>(binders.size()) - 1 - i);
                term.location = location(atom);
                return term;
            }
        }
        Term term = makeFreeVar(name);
        term.location = location(atom);
        return term;
    }
    if (check(TokenType::NUMBER)) {
        advance();
        try {
            Term term = makeNumber(std::stoi(atom.value));
            term.location = location(atom);
            return term;
        } catch (const std::out_of_range&) {
            fail(atom, "the integer literal '" + atom.value + "' is outside the supported range.");
        }
    }
    if (check(TokenType::MACRO)) {
        const std::string name = advance().value;
        if (name == current_definition_name) {
            fail(atom, "macro '" + current_definition_label
                       + "' refers to itself. Recursive macros are not supported.");
        }
        Term term = makeMacro(name);
        term.location = location(atom);
        return term;
    }
    if (check(TokenType::LPAREN)) {
        advance();
        Term inner = parseTerm();
        expect(TokenType::RPAREN, "a closing parenthesis ')'");
        return inner;
    }
    if (check(TokenType::IO)) {
        return parseIO();
    }
    if (check(TokenType::STRING)) {
        fail(atom, "quoted strings are only valid as the path argument of @readFile or @writeFile.");
    }

    std::string description = tokentype_to_string(atom.type);
    if (!atom.value.empty()) description += " '" + atom.value + "'";
    fail(atom, "expected an expression (a variable, number, macro, lambda, IO operation, or parenthesized expression), but found "
               + description + ".");
}

Term Parser::parseApplication() {
    Term left = parseAtom();
    while (startsAtom()) {
        Term right = parseAtom();
        const SourceLocation application_location = left.location;
        Term application = makeApplication(std::move(left), std::move(right));
        application.location = application_location;
        left = std::move(application);
    }
    return left;
}

Term Parser::parseLambda() {
    const Token lambda = expect(TokenType::LAMBDA, "a lambda 'L'");
    const std::string parameter = expect(TokenType::IDENTIFIER, "a parameter name").value;
    expect(TokenType::DOT, "a dot '.' after the lambda parameter");
    binders.push_back(parameter);
    Term body = parseTerm();
    binders.pop_back();

    Term result = makeLambda(std::move(body));
    result.location = location(lambda);
    return result;
}

Term Parser::parseTerm() {
    if (check(TokenType::LAMBDA)) return parseLambda();
    return parseApplication();
}

Term Parser::parseIO() {
    const Token io_token = expect(TokenType::IO, "an IO operation");
    std::vector<std::shared_ptr<Term>> arguments;

    expect(TokenType::LPAREN, "an opening parenthesis '(' after the IO operation");

    if (check(TokenType::COMMA)) {
        fail(peek(), "an IO operation cannot start its arguments with a comma; provide an argument first.");
    }

    if (check(TokenType::RPAREN)) {
        advance();
        Term result = makeIO(io_token.value, nullptr, nullptr);
        result.location = location(io_token);
        return result;
    }

    while (true) {
        if (arguments.empty() && check(TokenType::STRING)
            && (io_token.value == "readFile" || io_token.value == "writeFile")) {
            const Token path = advance();
            std::vector<int> bytes;
            bytes.reserve(path.value.size());
            for (const unsigned char byte : path.value) bytes.push_back(byte);
            Term path_list = makeChurchList(bytes);
            path_list.location = location(path);
            arguments.push_back(std::make_shared<Term>(std::move(path_list)));
        } else {
            if (check(TokenType::STRING)) {
                fail(peek(), "a quoted string is only valid as the first path argument of @readFile or @writeFile.");
            }
            arguments.push_back(std::make_shared<Term>(parseTerm()));
        }
        if (!check(TokenType::COMMA)) break;
        if (arguments.size() == 3) {
            fail(peek(), "an IO operation accepts at most three arguments.");
        }
        advance();
        if (check(TokenType::RPAREN)) {
            fail(peek(), "expected an argument after the comma.");
        }
    }

    expect(TokenType::RPAREN, "a closing parenthesis ')' after the IO arguments");

    const std::shared_ptr<Term> argument = arguments.size() > 0 ? arguments[0] : nullptr;
    const std::shared_ptr<Term> continuation = arguments.size() > 1 ? arguments[1] : nullptr;
    const std::shared_ptr<Term> third_argument = arguments.size() > 2 ? arguments[2] : nullptr;
    Term result = makeIO(io_token.value, argument, continuation, third_argument);
    result.location = location(io_token);
    return result;
}

Definition Parser::parseDefinition() {
    current_definition_name.clear();
    current_definition_label.clear();
    const Token start = peek();
    const bool is_macro = check(TokenType::MACRO);

    if (is_macro) {
        current_definition_name = advance().value;
        current_definition_label = "$" + current_definition_name;
    } else {
        current_definition_name = expect(TokenType::IDENTIFIER, "a definition name").value;
        current_definition_label = current_definition_name;
    }

    const SourceLocation definition_location = location(start);
    expect(TokenType::ASSIGN, "an assignment operator '=' after the definition name");
    Term term = parseTerm();
    expect(TokenType::SEMICOLON, "a semicolon ';' at the end of the definition");

    return makeDefinition(current_definition_name, std::move(term), is_macro, definition_location);
}

Program Parser::parseProgram() {
    Program program;
    binders.clear();
    current_definition_name.clear();
    current_definition_label.clear();

    while (!check(TokenType::END_OF_FILE)) {
        program.definitions.push_back(parseDefinition());
    }
    return program;
}
