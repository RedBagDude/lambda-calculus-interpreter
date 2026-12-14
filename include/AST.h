#pragma once

#include <string>
#include <variant>
#include <memory>
#include <vector>

struct Term;

/**
 * Declaration of the Structs of the AST
 */

//struct Number { int value; };

struct Variable { std::string name; };

struct Macro { std::string name; };

struct Application { 
    std::shared_ptr<Term> function; 
    std::shared_ptr<Term> argument; 
};

struct Lambda { 
    std::string parameter; 
    std::shared_ptr<Term> body; 
};

struct IO { 
    std::string function; 
    std::shared_ptr<Term> argument;
    std::shared_ptr<Term> continuation;
};

struct Term {
    std::variant<Variable, /*Number, */Macro, Application, Lambda, IO> value;
};

struct Definition {
    std::string name;
    Term term;
    bool isMacro;
};

struct Program {
    std::vector<Definition> definitions;
};

/**
 * Constructors for the AST Structs
 */

inline Term makeVariable(const std::string& name) { return Term{Variable{name}}; }

inline Term makeMacro(const std::string& name) { return Term{Macro{name}}; }

inline Term makeApplication(Term function, Term argument) {
    return Term{Application{std::make_shared<Term>(function), std::make_shared<Term>(argument)}};
}

inline Term makeLambda(const std::string& parameter, Term body) {
    return Term{Lambda{parameter, std::make_shared<Term>(body)}};
}

//Now makeNumber returns a Church numeral
inline Term makeNumber(int n) { 
    std::string f = "f_";
    std::string x = "x_";
    Term fv = makeVariable(f);
    Term body = makeVariable(x);
    for (int i = 0; i < n; ++i)
        body = makeApplication(fv, body);
    return makeLambda(f, makeLambda(x, body));
}

inline Term makeIO(const std::string& function, std::shared_ptr<Term> argument, 
    std::shared_ptr<Term> continuation) {
    return Term{IO{function, argument, continuation}};
}

inline Definition makeDefinition(const std::string& name, Term term, bool isMacro) {
    return Definition{name, term, isMacro};
}

// Function to convert a Term to a string representation

inline std::string termToString(const Term& term) {
    return std::visit([](const auto& value) -> std::string {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, Variable>) {
            return value.name;
        } else if constexpr (std::is_same_v<T, Macro>) {
            return "$" + value.name;
        } else if constexpr (std::is_same_v<T, Application>) {
            return "(" + termToString(*value.function) + " " + termToString(*value.argument) + ")";
        } else if constexpr (std::is_same_v<T, Lambda>) {
            return "L" + value.parameter + "." + termToString(*value.body);
        } else if constexpr (std::is_same_v<T, IO>) {
            std::string out = "@" + value.function + "(";
            if (value.argument) out += termToString(*value.argument);
            return out + ")";
        }
    }, term.value);
}