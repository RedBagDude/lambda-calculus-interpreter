#include "../include/Parser.h"

#include <sstream>

/** Returns the current token without consuming it. */
Token Parser::peek() const {
    if (currentTokenIndex < tokens.size()) {
        return tokens[currentTokenIndex];
    }
    return Token(TokenType::EndOfFile, "");
}

/** Consumes and returns the current token. */
Token Parser::advance() {
    if (currentTokenIndex < tokens.size()) {
        return tokens[currentTokenIndex++];
    }
    return Token(TokenType::EndOfFile, "");
}

/** Checks whether the current token has the requested type. */
bool Parser::check(TokenType type) const {
    return peek().type == type;
}

/** Associates a token with the definition currently being parsed. */
SourceLocation Parser::location(const Token& token) const {
    return SourceLocation{token.line, token.column, currentDefinitionLabel, token.sourceName};
}

/** Raises a syntax diagnostic containing the current definition's name. */
void Parser::fail(const Token&, const std::string& message) const {
    std::ostringstream error;
    const std::string detail =
        !message.empty() && message.back() == '.' ? message.substr(0, message.size() - 1) : message;
    error << "Syntax error: " << detail << " at definition "
          << (currentDefinitionLabel.empty() ? "<unknown>" : currentDefinitionLabel) << '.';
    throw std::runtime_error(error.str());
}

/** Requires a token of the requested type or raises a syntax diagnostic. */
Token Parser::expect(TokenType type, const std::string& what) {
    if (check(type)) {
        return advance();
    }

    const Token actual = peek();
    std::string description = tokenTypeToString(actual.type);
    if (!actual.value.empty()) {
        description += " '" + actual.value + "'";
    }
    fail(actual, "expected " + what + ", but found " + description + ".");
}

/** Reports whether the current token can begin an application atom. */
bool Parser::startsAtom() const {
    return check(TokenType::Identifier) || check(TokenType::Number) || check(TokenType::Io) ||
           check(TokenType::Macro) || check(TokenType::LeftParen);
}

/** Parses a variable, literal, IO operation, or parenthesized expression. */
Term Parser::parseAtom() {
    const Token atom = peek();
    if (check(TokenType::Identifier)) {
        const std::string name = advance().value;
        for (int index = static_cast<int>(binders.size()) - 1; index >= 0; --index) {
            if (binders[index] == name) {
                Term term = makeBoundVar(static_cast<int>(binders.size()) - 1 - index);
                term.location = location(atom);
                return term;
            }
        }
        Term term = makeFreeVar(name);
        term.location = location(atom);
        return term;
    }

    if (check(TokenType::Number)) {
        advance();
        try {
            Term term = makeNumber(std::stoi(atom.value));
            term.location = location(atom);
            return term;
        } catch (const std::out_of_range&) {
            fail(atom, "the integer literal '" + atom.value + "' is outside the supported range.");
        }
    }

    if (check(TokenType::Macro)) {
        const std::string name = advance().value;
        if (name == currentDefinitionName) {
            fail(atom, "macro '" + currentDefinitionLabel +
                           "' refers to itself. Recursive macros are not supported.");
        }
        Term term = makeMacro(name);
        term.location = location(atom);
        return term;
    }

    if (check(TokenType::LeftParen)) {
        advance();
        Term inner = parseTerm();
        expect(TokenType::RightParen, "a closing parenthesis ')'");
        return inner;
    }

    if (check(TokenType::Io)) {
        return parseIo();
    }

    if (check(TokenType::String)) {
        fail(atom,
             "quoted strings are only valid as the path argument of @readFile or @writeFile.");
    }

    std::string description = tokenTypeToString(atom.type);
    if (!atom.value.empty()) {
        description += " '" + atom.value + "'";
    }
    fail(atom, "expected an expression (a variable, number, macro, lambda, IO operation, "
               "or parenthesized expression), but found " +
                   description + ".");
}

/** Parses left-associative function application. */
Term Parser::parseApplication() {
    Term left = parseAtom();
    while (startsAtom()) {
        Term right = parseAtom();
        const SourceLocation applicationLocation = left.location;
        Term application = makeApplication(std::move(left), std::move(right));
        application.location = applicationLocation;
        left = std::move(application);
    }
    return left;
}

/** Parses a lambda abstraction and scopes its parameter. */
Term Parser::parseLambda() {
    const Token lambda = expect(TokenType::Lambda, "a lambda 'L'");
    const std::string parameter = expect(TokenType::Identifier, "a parameter name").value;
    expect(TokenType::Dot, "a dot '.' after the lambda parameter");
    binders.push_back(parameter);
    Term body = parseTerm();
    binders.pop_back();

    Term result = makeLambda(std::move(body));
    result.location = location(lambda);
    return result;
}

/** Parses a complete expression. */
Term Parser::parseTerm() {
    if (check(TokenType::Lambda)) {
        return parseLambda();
    }
    return parseApplication();
}

/** Parses an IO operation and its optional arguments. */
Term Parser::parseIo() {
    const Token ioToken = expect(TokenType::Io, "an IO operation");
    std::vector<std::shared_ptr<Term>> arguments;

    expect(TokenType::LeftParen, "an opening parenthesis '(' after the IO operation");
    if (check(TokenType::Comma)) {
        fail(peek(),
             "an IO operation cannot start its arguments with a comma; provide an argument first.");
    }

    if (check(TokenType::RightParen)) {
        advance();
        Term result = makeIo(ioToken.value, nullptr, nullptr);
        result.location = location(ioToken);
        return result;
    }

    while (true) {
        if (arguments.empty() && check(TokenType::String) &&
            (ioToken.value == "readFile" || ioToken.value == "writeFile")) {
            const Token path = advance();
            std::vector<int> bytes;
            bytes.reserve(path.value.size());
            for (const unsigned char byte : path.value) {
                bytes.push_back(byte);
            }
            Term pathList = makeChurchList(bytes);
            pathList.location = location(path);
            arguments.push_back(std::make_shared<Term>(std::move(pathList)));
        } else {
            if (check(TokenType::String)) {
                fail(peek(), "a quoted string is only valid as the first path argument of "
                             "@readFile or @writeFile.");
            }
            arguments.push_back(std::make_shared<Term>(parseTerm()));
        }

        if (!check(TokenType::Comma)) {
            break;
        }
        if (arguments.size() == 3) {
            fail(peek(), "an IO operation accepts at most three arguments.");
        }
        advance();
        if (check(TokenType::RightParen)) {
            fail(peek(), "expected an argument after the comma.");
        }
    }

    expect(TokenType::RightParen, "a closing parenthesis ')' after the IO arguments");

    const std::shared_ptr<Term> argument = arguments.size() > 0 ? arguments[0] : nullptr;
    const std::shared_ptr<Term> continuation = arguments.size() > 1 ? arguments[1] : nullptr;
    const std::shared_ptr<Term> thirdArgument = arguments.size() > 2 ? arguments[2] : nullptr;
    Term result = makeIo(ioToken.value, argument, continuation, thirdArgument);
    result.location = location(ioToken);
    return result;
}

/** Parses one macro or executable definition. */
Definition Parser::parseDefinition() {
    currentDefinitionName.clear();
    currentDefinitionLabel.clear();
    const Token start = peek();
    const bool isMacro = check(TokenType::Macro);

    if (isMacro) {
        currentDefinitionName = advance().value;
        currentDefinitionLabel = "$" + currentDefinitionName;
    } else {
        currentDefinitionName = expect(TokenType::Identifier, "a definition name").value;
        currentDefinitionLabel = currentDefinitionName;
    }

    const SourceLocation definitionLocation = location(start);
    expect(TokenType::Assign, "an assignment operator '=' after the definition name");
    Term term = parseTerm();
    expect(TokenType::Semicolon, "a semicolon ';' at the end of the definition");

    return makeDefinition(currentDefinitionName, std::move(term), isMacro, definitionLocation);
}

/** Parses all definitions until the end-of-file token. */
Program Parser::parseProgram() {
    Program program;
    binders.clear();
    currentDefinitionName.clear();
    currentDefinitionLabel.clear();

    while (!check(TokenType::EndOfFile)) {
        program.definitions.push_back(parseDefinition());
    }
    return program;
}
