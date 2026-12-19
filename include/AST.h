#pragma once

#include "SourceLocation.h"

#include <memory>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

struct Term;

/** Represents a bound variable by its de Bruijn index. */
struct BoundVar {
    int index; ///< Number of binders between this occurrence and its binder.
};

/** Represents a variable that is not bound by a lambda in the current term. */
struct FreeVar {
    std::string name; ///< The source-level variable name.
};

/** Represents a reference to a named macro definition. */
struct Macro {
    std::string name; ///< The macro name without its `$` prefix.
};

/** Represents function application in the lambda calculus. */
struct Application {
    std::shared_ptr<Term> function; ///< The function expression.
    std::shared_ptr<Term> argument; ///< The argument expression.
};

/** Represents a lambda abstraction. */
struct Lambda {
    std::shared_ptr<Term> body; ///< The abstraction body.
};

/** Represents one of the language's built-in IO operations. */
struct Io {
    std::string function;                ///< The IO operation name without its `@` prefix.
    std::shared_ptr<Term> argument;      ///< The first IO argument, when present.
    std::shared_ptr<Term> continuation;  ///< The second argument or continuation, when present.
    std::shared_ptr<Term> thirdArgument; ///< The optional third `@writeFile` continuation.
};

/**
 * Stores an AST node and its original source location.
 *
 * The destructor detaches child nodes iteratively so deeply nested terms do not
 * recursively destroy their shared-pointer tree on the C++ call stack.
 */
struct Term {
    std::variant<BoundVar, FreeVar, Macro, Application, Lambda, Io> value; ///< The node payload.
    SourceLocation location; ///< The source definition and original token position.

    /** Creates a default-initialized term. */
    Term() = default;

    /** Copies a term and its shared AST children. */
    Term(const Term&) = default;

    /** Moves a term and its shared AST children. */
    Term(Term&&) = default;

    /** Replaces this term with a copy of another term. */
    Term& operator=(const Term&) = default;

    /** Replaces this term with the contents of another term. */
    Term& operator=(Term&&) = default;

    /** Constructs a term directly from one of its variant node types. */
    template <typename T, std::enable_if_t<!std::is_same_v<std::decay_t<T>, Term>, int> = 0>
    Term(T&& node) : value(std::forward<T>(node)) {}

    /** Releases deeply nested AST children without recursive destruction. */
    ~Term() noexcept {
        std::vector<std::shared_ptr<Term>> pending;
        const auto detachChildren = [&pending](Term& term) {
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
            } else if (auto* io = std::get_if<Io>(&term.value)) {
                if (io->argument) {
                    pending.push_back(std::move(io->argument));
                    hasChildren = true;
                }
                if (io->continuation) {
                    pending.push_back(std::move(io->continuation));
                    hasChildren = true;
                }
                if (io->thirdArgument) {
                    pending.push_back(std::move(io->thirdArgument));
                    hasChildren = true;
                }
            }

            if (hasChildren) {
                term.value = BoundVar{0};
            }
        };

        detachChildren(*this);
        while (!pending.empty()) {
            auto child = std::move(pending.back());
            pending.pop_back();
            if (child && child.use_count() == 1) {
                detachChildren(*child);
            }
        }
    }
};

/** Stores one macro or executable definition in a program. */
struct Definition {
    std::string name;        ///< The definition name without a macro prefix.
    Term term;               ///< The definition's parsed expression.
    bool isMacro;            ///< Whether the definition is a `$` macro.
    SourceLocation location; ///< The location of the definition name.
};

/** Stores all definitions parsed from one source program. */
struct Program {
    std::vector<Definition> definitions; ///< Definitions in source order.
};

/** Creates a bound-variable term with the given de Bruijn index. */
inline Term makeBoundVar(int index) {
    return Term{BoundVar{index}};
}

/** Creates a free-variable term with the given name. */
inline Term makeFreeVar(std::string name) {
    return Term{FreeVar{std::move(name)}};
}

/** Creates a lambda term from its body. */
inline Term makeLambda(Term body) {
    return Term{Lambda{std::make_shared<Term>(std::move(body))}};
}

/** Creates a macro-reference term with the given name. */
inline Term makeMacro(const std::string& name) {
    return Term{Macro{name}};
}

/** Creates an application term from its function and argument. */
inline Term makeApplication(Term function, Term argument) {
    return Term{Application{std::make_shared<Term>(std::move(function)),
                            std::make_shared<Term>(std::move(argument))}};
}

/** Builds the AST representation of a non-negative Church numeral. */
inline Term makeNumber(int number) {
    Term body = makeBoundVar(0);
    for (int index = 0; index < number; ++index) {
        body = makeApplication(makeBoundVar(1), std::move(body));
    }
    return makeLambda(makeLambda(std::move(body)));
}

/** Builds a Church-encoded list containing the supplied integer values. */
inline Term makeChurchList(const std::vector<int>& values) {
    Term list = makeLambda(makeLambda(makeBoundVar(0)));
    for (auto value = values.rbegin(); value != values.rend(); ++value) {
        Term tail =
            makeApplication(makeApplication(std::move(list), makeBoundVar(1)), makeBoundVar(0));
        Term cell =
            makeApplication(makeApplication(makeBoundVar(1), makeNumber(*value)), std::move(tail));
        list = makeLambda(makeLambda(std::move(cell)));
    }
    return list;
}

/** Creates an IO term with up to three arguments. */
inline Term makeIo(const std::string& function, std::shared_ptr<Term> argument,
                   std::shared_ptr<Term> continuation,
                   std::shared_ptr<Term> thirdArgument = nullptr) {
    return Term{
        Io{function, std::move(argument), std::move(continuation), std::move(thirdArgument)}};
}

/** Creates a definition and preserves its source location. */
inline Definition makeDefinition(const std::string& name, Term term, bool isMacro,
                                 SourceLocation location = {}) {
    return Definition{name, std::move(term), isMacro, std::move(location)};
}

/** Adds every free variable found in a term to the output set. */
inline void collectFreeVars(const Term& term, std::set<std::string>& output) {
    if (std::holds_alternative<FreeVar>(term.value)) {
        output.insert(std::get<FreeVar>(term.value).name);
    } else if (std::holds_alternative<Application>(term.value)) {
        const auto& application = std::get<Application>(term.value);
        collectFreeVars(*application.function, output);
        collectFreeVars(*application.argument, output);
    } else if (std::holds_alternative<Lambda>(term.value)) {
        collectFreeVars(*std::get<Lambda>(term.value).body, output);
    } else if (std::holds_alternative<Io>(term.value)) {
        const Io& io = std::get<Io>(term.value);
        if (io.argument) {
            collectFreeVars(*io.argument, output);
        }
        if (io.continuation) {
            collectFreeVars(*io.continuation, output);
        }
        if (io.thirdArgument) {
            collectFreeVars(*io.thirdArgument, output);
        }
    }
}

/** Generates a fresh display name that avoids all free-variable names. */
inline std::string freshDisplayName(std::set<std::string>& usedNames) {
    static const char* baseNames[] = {"x", "y", "z"};
    for (int index = 0; index < 10000; ++index) {
        const std::string candidate =
            std::string(baseNames[index % 3]) + (index < 3 ? "" : std::to_string(index / 3));
        if (!usedNames.count(candidate)) {
            usedNames.insert(candidate);
            return candidate;
        }
    }
    return "v";
}

/** Renders a term while maintaining binder names and avoiding capture. */
inline std::string toStringImpl(const Term& term, std::vector<std::string>& binders,
                                std::set<std::string>& usedNames) {
    if (std::holds_alternative<BoundVar>(term.value)) {
        const int index = std::get<BoundVar>(term.value).index;
        const int binderPosition = static_cast<int>(binders.size()) - 1 - index;
        return (binderPosition >= 0 && binderPosition < static_cast<int>(binders.size()))
                   ? binders[binderPosition]
                   : "?";
    }
    if (std::holds_alternative<FreeVar>(term.value)) {
        return std::get<FreeVar>(term.value).name;
    }
    if (std::holds_alternative<Macro>(term.value)) {
        return "$" + std::get<Macro>(term.value).name;
    }
    if (std::holds_alternative<Application>(term.value)) {
        const auto& application = std::get<Application>(term.value);
        return "(" + toStringImpl(*application.function, binders, usedNames) + " " +
               toStringImpl(*application.argument, binders, usedNames) + ")";
    }
    if (std::holds_alternative<Lambda>(term.value)) {
        const std::string name = freshDisplayName(usedNames);
        binders.push_back(name);
        const std::string body =
            toStringImpl(*std::get<Lambda>(term.value).body, binders, usedNames);
        binders.pop_back();
        return "L" + name + "." + body;
    }
    if (std::holds_alternative<Io>(term.value)) {
        const auto& io = std::get<Io>(term.value);
        std::string output = "@" + io.function + "(";
        bool hasArgument = false;
        const auto appendArgument = [&](const std::shared_ptr<Term>& argument) {
            if (!argument) {
                return;
            }
            if (hasArgument) {
                output += ", ";
            }
            output += toStringImpl(*argument, binders, usedNames);
            hasArgument = true;
        };
        appendArgument(io.argument);
        appendArgument(io.continuation);
        appendArgument(io.thirdArgument);
        return output + ")";
    }
    return "?";
}

/** Converts a term to readable lambda-calculus source notation. */
inline std::string termToString(const Term& term) {
    std::set<std::string> usedNames;
    collectFreeVars(term, usedNames);
    std::vector<std::string> binders;
    return toStringImpl(term, binders, usedNames);
}

/** Compares terms for alpha-equivalence, including their IO arguments. */
inline bool operator==(const Term& left, const Term& right) {
    if (left.value.index() != right.value.index()) {
        return false;
    }

    if (const auto* boundVariable = std::get_if<BoundVar>(&left.value)) {
        return boundVariable->index == std::get<BoundVar>(right.value).index;
    }
    if (const auto* freeVariable = std::get_if<FreeVar>(&left.value)) {
        return freeVariable->name == std::get<FreeVar>(right.value).name;
    }
    if (const auto* macro = std::get_if<Macro>(&left.value)) {
        return macro->name == std::get<Macro>(right.value).name;
    }
    if (const auto* application = std::get_if<Application>(&left.value)) {
        const auto& other = std::get<Application>(right.value);
        return *application->function == *other.function &&
               *application->argument == *other.argument;
    }
    if (const auto* lambda = std::get_if<Lambda>(&left.value)) {
        return *lambda->body == *std::get<Lambda>(right.value).body;
    }
    if (const auto* io = std::get_if<Io>(&left.value)) {
        const auto& other = std::get<Io>(right.value);
        if (io->function != other.function) {
            return false;
        }
        const bool argumentsEqual =
            (!io->argument && !other.argument) ||
            (io->argument && other.argument && *io->argument == *other.argument);
        const bool continuationsEqual =
            (!io->continuation && !other.continuation) ||
            (io->continuation && other.continuation && *io->continuation == *other.continuation);
        const bool thirdArgumentsEqual = (!io->thirdArgument && !other.thirdArgument) ||
                                         (io->thirdArgument && other.thirdArgument &&
                                          *io->thirdArgument == *other.thirdArgument);
        return argumentsEqual && continuationsEqual && thirdArgumentsEqual;
    }
    return false;
}

/** Checks a term's bound variables with the current number of active binders. */
inline bool isWellScopedAt(const Term& term, int binderCount) {
    if (const auto* boundVariable = std::get_if<BoundVar>(&term.value)) {
        return boundVariable->index >= 0 && boundVariable->index < binderCount;
    }
    if (std::holds_alternative<FreeVar>(term.value) || std::holds_alternative<Macro>(term.value)) {
        return true;
    }
    if (const auto* application = std::get_if<Application>(&term.value)) {
        return isWellScopedAt(*application->function, binderCount) &&
               isWellScopedAt(*application->argument, binderCount);
    }
    if (const auto* lambda = std::get_if<Lambda>(&term.value)) {
        return isWellScopedAt(*lambda->body, binderCount + 1);
    }
    if (const auto* io = std::get_if<Io>(&term.value)) {
        return (!io->argument || isWellScopedAt(*io->argument, binderCount)) &&
               (!io->continuation || isWellScopedAt(*io->continuation, binderCount)) &&
               (!io->thirdArgument || isWellScopedAt(*io->thirdArgument, binderCount));
    }
    return true;
}

/** Checks that a term has no unbound de Bruijn indices. */
inline bool isWellScoped(const Term& term) {
    return isWellScopedAt(term, 0);
}
