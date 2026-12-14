#pragma once

#include <string>
#include <variant>
#include <memory>
#include <vector>

struct Term;

/**
 * Declaration of the Structs of the AST
 */

struct BoundVar { int index; };
struct FreeVar { std::string name; };

struct Macro { std::string name; };

struct Application { 
    std::shared_ptr<Term> function; 
    std::shared_ptr<Term> argument; 
};

struct Lambda { std::shared_ptr<Term> body;  };

struct IO { 
    std::string function; 
    std::shared_ptr<Term> argument;
    std::shared_ptr<Term> continuation;
};

struct Term {
    std::variant<BoundVar, FreeVar, Macro, Application, Lambda, IO> value;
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

inline Term makeBoundVar(int i) {
    return Term{BoundVar{i}};
}

inline Term makeFreeVar(std::string name) {
    return Term{FreeVar{std::move(name)}};
}

inline Term makeLambda(Term body) { return Term{Lambda{std::make_shared<Term>(std::move(body))}}; }

inline Term makeMacro(const std::string& name) { return Term{Macro{name}}; }

inline Term makeApplication(Term function, Term argument) {
    return Term{Application{std::make_shared<Term>(function), std::make_shared<Term>(argument)}};
}

//Now makeNumber returns a Church numeral
inline Term makeNumber(int n) {
    Term body = makeBoundVar(0);                             
    for (int i = 0; i < n; ++i)
        body = makeApplication(makeBoundVar(1), body);       
    return makeLambda(makeLambda(body));                     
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