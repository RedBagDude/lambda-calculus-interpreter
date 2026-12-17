#pragma once

#include <string>
#include <variant>
#include <memory>
#include <vector>
#include <set>
#include <type_traits>
#include <utility>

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

    Term() = default;
    Term(const Term&) = default;
    Term(Term&&) = default;
    Term& operator=(const Term&) = default;
    Term& operator=(Term&&) = default;
    template <typename T, std::enable_if_t<
        !std::is_same_v<std::decay_t<T>, Term>, int> = 0>
    Term(T&& node) : value(std::forward<T>(node)) {}

    ~Term() noexcept {
        std::vector<std::shared_ptr<Term>> pending;
        auto detachChildren = [&pending](Term& term) {
            bool hasChildren = false;
            if (auto* application = std::get_if<Application>(&term.value)) {
                if (application->function) {
                    pending.push_back(std::move(application->function));
                    hasChildren = true;
                }
                if (application->argument) {
                    pending.push_back(std::move(application->argument));
                    hasChildren = true;
                }
            } else if (auto* lambda = std::get_if<Lambda>(&term.value)) {
                if (lambda->body) {
                    pending.push_back(std::move(lambda->body));
                    hasChildren = true;
                }
            } else if (auto* io = std::get_if<IO>(&term.value)) {
                if (io->argument) {
                    pending.push_back(std::move(io->argument));
                    hasChildren = true;
                }
                if (io->continuation) {
                    pending.push_back(std::move(io->continuation));
                    hasChildren = true;
                }
            }

            if (hasChildren) term.value = BoundVar{0};
        };

        detachChildren(*this);
        while (!pending.empty()) {
            auto child = std::move(pending.back());
            pending.pop_back();
            if (child && child.use_count() == 1) detachChildren(*child);
        }
    }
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

// Functions to convert a Term to a string representation

inline void collectFreeVars(const Term& t, std::set<std::string>& out) {
    if (std::holds_alternative<FreeVar>(t.value))
        out.insert(std::get<FreeVar>(t.value).name);
    else if (std::holds_alternative<Application>(t.value)) {
        auto& app = std::get<Application>(t.value);
        collectFreeVars(*app.function, out);
        collectFreeVars(*app.argument, out);
    }
    else if (std::holds_alternative<Lambda>(t.value))
        collectFreeVars(*std::get<Lambda>(t.value).body, out);
}

inline std::string fresh_display_name(std::set<std::string>& used) {
    static const char* base[] = {"x", "y", "z"};
    for (int n = 0; n < 10000; ++n) {
        std::string candidate = std::string(base[n % 3]) + (n < 3 ? "" : std::to_string(n / 3));
        if (!used.count(candidate)) {
            used.insert(candidate);
            return candidate;
        }
    }
    return "v";
}

inline std::string to_string_impl
        (const Term& t, std::vector<std::string>& binders, std::set<std::string>& used) {
    if (std::holds_alternative<BoundVar>(t.value)) {
        int i = std::get<BoundVar>(t.value).index;
        int pos = (int)binders.size() - 1 - i;
        return (pos >= 0 && pos < (int)binders.size()) ? binders[pos] : "?";
    }
    if (std::holds_alternative<FreeVar>(t.value))
        return std::get<FreeVar>(t.value).name;
    if (std::holds_alternative<Macro>(t.value))
        return "$" + std::get<Macro>(t.value).name;
    if (std::holds_alternative<Application>(t.value)) {
        auto& app = std::get<Application>(t.value);
        return "(" + to_string_impl(*app.function, binders, used)
             + " " + to_string_impl(*app.argument, binders, used) + ")";
    }
    if (std::holds_alternative<Lambda>(t.value)) {
        std::string name = fresh_display_name(used);
        binders.push_back(name);
        std::string body = to_string_impl(*std::get<Lambda>(t.value).body, binders, used);
        binders.pop_back();
        return "L" + name + "." + body;
    }
    if (std::holds_alternative<IO>(t.value)) {
        auto& io = std::get<IO>(t.value);
        std::string out = "@" + io.function + "(";
        if (io.argument) out += to_string_impl(*io.argument, binders, used);
        return out + ")";
    }
    return "?";
}

inline std::string termToString(const Term& t) {
    std::set<std::string> used;
    collectFreeVars(t, used);
    std::vector<std::string> binders;
    return to_string_impl(t, binders, used);
}

//Alpha equivalence overloading
inline bool operator==(const Term& a, const Term& b) {
    if (a.value.index() != b.value.index()) return false;

    if (auto* x = std::get_if<BoundVar>(&a.value))
        return x->index == std::get<BoundVar>(b.value).index;

    if (auto* x = std::get_if<FreeVar>(&a.value))
        return x->name == std::get<FreeVar>(b.value).name;

    if (auto* x = std::get_if<Macro>(&a.value))
        return x->name == std::get<Macro>(b.value).name;

    if (auto* x = std::get_if<Application>(&a.value)) {
        auto& y = std::get<Application>(b.value);
        return *x->function == *y.function && *x->argument == *y.argument;
    }

    if (auto* x = std::get_if<Lambda>(&a.value))
        return *x->body == *std::get<Lambda>(b.value).body;

    if (auto* x = std::get_if<IO>(&a.value)) {
        auto& y = std::get<IO>(b.value);
        if (x->function != y.function) return false;
        bool arg_ok  = (!x->argument && !y.argument)     || (x->argument && y.argument     && *x->argument == *y.argument);
        bool cont_ok = (!x->continuation && !y.continuation) || (x->continuation && y.continuation && *x->continuation == *y.continuation);
        return arg_ok && cont_ok;
    }

    return false;
}

//Function for checking t he validity of bounded vars
inline bool lc_at(const Term& t, int k) {
    if (auto* x = std::get_if<BoundVar>(&t.value))    return x->index < k;
    if (std::holds_alternative<FreeVar>(t.value))     return true;
    if (std::holds_alternative<Macro>(t.value))       return true;
    if (auto* x = std::get_if<Application>(&t.value)) return lc_at(*x->function, k) && lc_at(*x->argument, k);
    if (auto* x = std::get_if<Lambda>(&t.value))      return lc_at(*x->body, k + 1);
    if (auto* x = std::get_if<IO>(&t.value)) {
        bool a = !x->argument     || lc_at(*x->argument, k);
        bool c = !x->continuation || lc_at(*x->continuation, k);
        return a && c;
    }
    return true;
}

inline bool lc(const Term& t) { return lc_at(t, 0); }