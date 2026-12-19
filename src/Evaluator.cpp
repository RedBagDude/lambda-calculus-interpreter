#include "../include/Evaluator.h"
#include <fstream>
#include <iterator>
#include <limits>
#include <sstream>
#include <utility>
#include <variant>

namespace {

/** Marks diagnostics that have already been enriched with definition context. */
class EvaluationError : public std::runtime_error {
  public:
    /** Creates a contextual evaluation error with its final display message. */
    explicit EvaluationError(const std::string& message) : std::runtime_error(message) {}
};

/** Formats a runtime failure and attributes it to the originating definition. */
std::string describeEvaluationError(const SourceLocation& location, const std::string& message) {
    std::ostringstream result;
    const std::string detail =
        !message.empty() && message.back() == '.' ? message.substr(0, message.size() - 1) : message;
    result << "Evaluation error: " << detail << " at definition "
           << (location.definitionName.empty() ? "<unknown>" : location.definitionName) << '.';
    return result.str();
}
} // namespace

//---------------------------------------------
// Helper functions
//---------------------------------------------
Term Evaluator::substituteBoundVariable(const Term& t, int k, const Term& u) {
    /** Shifts indices in a replacement term while respecting nested binders. */
    auto lift = [&](auto&& self, const Term& term, int amount, int cutoff) -> Term {
        if (amount == 0)
            return term;

        if (std::holds_alternative<BoundVar>(term.value)) {
            int index = std::get<BoundVar>(term.value).index;
            return makeBoundVar(index >= cutoff ? index + amount : index);
        }
        if (std::holds_alternative<Application>(term.value)) {
            const auto& app = std::get<Application>(term.value);
            return makeApplication(self(self, *app.function, amount, cutoff),
                                   self(self, *app.argument, amount, cutoff));
        }
        if (std::holds_alternative<Lambda>(term.value)) {
            return makeLambda(self(self, *std::get<Lambda>(term.value).body, amount, cutoff + 1));
        }
        if (std::holds_alternative<Io>(term.value)) {
            Io io = std::get<Io>(term.value);
            if (io.argument) {
                io.argument = std::make_shared<Term>(self(self, *io.argument, amount, cutoff));
            }
            if (io.continuation) {
                io.continuation =
                    std::make_shared<Term>(self(self, *io.continuation, amount, cutoff));
            }
            if (io.thirdArgument) {
                io.thirdArgument =
                    std::make_shared<Term>(self(self, *io.thirdArgument, amount, cutoff));
            }
            return Term{io};
        }
        return term;
    };

    /** Opens the target binder and adjusts indices in the remaining term. */
    auto openRec = [&](auto&& self, const Term& term, int depth) -> Term {
        if (std::holds_alternative<BoundVar>(term.value)) {
            int index = std::get<BoundVar>(term.value).index;
            int target = k + depth;
            if (index == target)
                return lift(lift, u, depth, 0);
            if (index > target)
                return makeBoundVar(index - 1);
            return term;
        }
        if (std::holds_alternative<FreeVar>(term.value))
            return term;
        if (std::holds_alternative<Macro>(term.value))
            return term;
        if (std::holds_alternative<Application>(term.value)) {
            const auto& app = std::get<Application>(term.value);
            return makeApplication(self(self, *app.function, depth),
                                   self(self, *app.argument, depth));
        }
        if (std::holds_alternative<Lambda>(term.value)) {
            return makeLambda(self(self, *std::get<Lambda>(term.value).body, depth + 1));
        }
        if (std::holds_alternative<Io>(term.value)) {
            Io io = std::get<Io>(term.value);
            if (io.argument) {
                io.argument = std::make_shared<Term>(self(self, *io.argument, depth));
            }
            if (io.continuation) {
                io.continuation = std::make_shared<Term>(self(self, *io.continuation, depth));
            }
            if (io.thirdArgument) {
                io.thirdArgument = std::make_shared<Term>(self(self, *io.thirdArgument, depth));
            }
            return Term{io};
        }
        return term;
    };

    return openRec(openRec, t, 0);
}

Term Evaluator::substituteFreeVariable(const Term& t, const std::string& x, const Term& u) {
    if (std::holds_alternative<BoundVar>(t.value))
        return t;

    if (std::holds_alternative<FreeVar>(t.value)) {
        return std::get<FreeVar>(t.value).name == x ? u : t;
    }

    if (std::holds_alternative<Macro>(t.value))
        return t;

    if (std::holds_alternative<Application>(t.value)) {
        auto& app = std::get<Application>(t.value);
        return makeApplication(substituteFreeVariable(*app.function, x, u),
                               substituteFreeVariable(*app.argument, x, u));
    }

    if (std::holds_alternative<Lambda>(t.value)) {
        return makeLambda(substituteFreeVariable(*std::get<Lambda>(t.value).body, x, u));
    }

    if (std::holds_alternative<Io>(t.value)) {
        Io io = std::get<Io>(t.value);

        if (io.argument) {
            io.argument = std::make_shared<Term>(substituteFreeVariable(*io.argument, x, u));
        }

        if (io.continuation) {
            io.continuation =
                std::make_shared<Term>(substituteFreeVariable(*io.continuation, x, u));
        }
        if (io.thirdArgument) {
            io.thirdArgument =
                std::make_shared<Term>(substituteFreeVariable(*io.thirdArgument, x, u));
        }

        return Term{io};
    }

    return t;
}

//---------------------------------------------
// Church encoding to number
//---------------------------------------------

std::optional<int> Evaluator::asNumber(const Term& t) {
    if (!std::holds_alternative<Lambda>(t.value))
        return std::nullopt;
    const Lambda& lambdaFunction = std::get<Lambda>(t.value);
    if (!lambdaFunction.body || !std::holds_alternative<Lambda>(lambdaFunction.body->value))
        return std::nullopt;
    const Lambda& lambdaArgument = std::get<Lambda>(lambdaFunction.body->value);

    const Term* cur = lambdaArgument.body.get();
    int count = 0;
    while (true) {
        if (std::holds_alternative<BoundVar>(cur->value)) {
            return std::get<BoundVar>(cur->value).index == 0 ? std::optional<int>(count)
                                                             : std::nullopt;
        }
        if (!std::holds_alternative<Application>(cur->value))
            return std::nullopt;
        auto& app = std::get<Application>(cur->value);
        if (!std::holds_alternative<BoundVar>(app.function->value))
            return std::nullopt;
        if (std::get<BoundVar>(app.function->value).index != 1)
            return std::nullopt;
        if (count == std::numeric_limits<int>::max())
            return std::nullopt;
        ++count;
        cur = app.argument.get();
    }
}

std::vector<int> Evaluator::asNumberList(const Term& term) {
    std::vector<int> values;
    if (!std::holds_alternative<Lambda>(term.value)) {
        throw std::runtime_error("expected a Church-encoded list beginning with two lambdas.");
    }
    const Term* innerLambda = std::get<Lambda>(term.value).body.get();
    if (!innerLambda || !std::holds_alternative<Lambda>(innerLambda->value)) {
        throw std::runtime_error("expected a Church-encoded list beginning with two lambdas.");
    }

    const Term* body = std::get<Lambda>(innerLambda->value).body.get();
    while (body) {
        if (std::holds_alternative<BoundVar>(body->value) &&
            std::get<BoundVar>(body->value).index == 0) {
            return values;
        }

        if (!std::holds_alternative<Application>(body->value)) {
            throw std::runtime_error(
                "malformed Church list: expected a cell or the empty-list value.");
        }
        const Application& applyTail = std::get<Application>(body->value);
        if (!applyTail.function ||
            !std::holds_alternative<Application>(applyTail.function->value)) {
            throw std::runtime_error(
                "malformed Church list cell: expected the constructor applied to an element.");
        }
        const Application& applyElement = std::get<Application>(applyTail.function->value);
        if (!applyElement.function ||
            !std::holds_alternative<BoundVar>(applyElement.function->value) ||
            std::get<BoundVar>(applyElement.function->value).index != 1) {
            throw std::runtime_error(
                "malformed Church list cell: expected the current list constructor.");
        }

        if (!applyElement.argument) {
            throw std::runtime_error("malformed Church list cell: the element is missing.");
        }
        const std::optional<int> value = asNumber(*applyElement.argument);
        if (!value) {
            throw std::runtime_error(
                "the Church list contains an element that is not a Church numeral.");
        }
        values.push_back(*value);
        body = applyTail.argument.get();
    }
    throw std::runtime_error("malformed Church list: the tail is missing.");
}

//---------------------------------------------
// Evaluation
//---------------------------------------------

/** Represents a lazily evaluated value independently of the source AST. */
struct Evaluator::NeedValue {
    /** A lambda body paired with the environment in which it was created. */
    struct Closure {
        Term body;                   ///< The unevaluated lambda body.
        NeedEnvironment environment; ///< Bindings captured by the closure.
    };

    /** A de Bruijn level used when reifying a bound variable. */
    struct BoundLevel {
        int level; ///< The binder's absolute level in the current evaluation.
    };

    /** A neutral function application with a suspended argument. */
    struct NeutralApplication {
        std::shared_ptr<NeedValue> function; ///< The evaluated neutral function.
        std::shared_ptr<NeedThunk> argument; ///< The unevaluated argument.
    };

    std::variant<Closure, BoundLevel, FreeVar, NeutralApplication> value; ///< Runtime value kind.
    std::map<int, Term> quotedForms; ///< Normal forms cached by reification depth.

    /** Wraps one runtime value alternative. */
    template <typename T> explicit NeedValue(T value) : value(std::move(value)) {}
};

/** Stores a suspended expression and memoizes its evaluated value. */
struct Evaluator::NeedThunk {
    Term expression;                   ///< The expression suspended by this thunk.
    NeedEnvironment environment;       ///< Bindings captured when the thunk was created.
    std::shared_ptr<NeedValue> cached; ///< The memoized result, when forced.
    int level;                         ///< Evaluation depth associated with the expression.
    bool evaluating = false;

    /** Creates a thunk for a source expression and its lexical environment. */
    NeedThunk(const Term& expression, const NeedEnvironment& environment, int level)
        : expression(expression), environment(environment), level(level) {}

    /** Creates an already-forced thunk from a runtime value. */
    NeedThunk(std::shared_ptr<NeedValue> cached, int level)
        : expression(makeBoundVar(0)), cached(std::move(cached)), level(level) {}
};

std::shared_ptr<Evaluator::NeedValue>
Evaluator::forceNeed(const std::shared_ptr<NeedThunk>& thunk) {
    if (thunk->cached)
        return thunk->cached;
    // Detect a self-demanding thunk instead of recursing indefinitely.
    if (thunk->evaluating)
        throw std::runtime_error(
            "a lazy argument demanded itself while it was already being evaluated; "
            "this usually indicates a non-terminating recursive term.");

    thunk->evaluating = true;
    try {
        thunk->cached = evalNeed(thunk->expression, thunk->environment, thunk->level);
        thunk->evaluating = false;
        return thunk->cached;
    } catch (...) {
        thunk->evaluating = false;
        throw;
    }
}

std::shared_ptr<Evaluator::NeedValue> Evaluator::evalNeed(const Term& term,
                                                          const NeedEnvironment& env, int level) {
    try {
        if (std::holds_alternative<BoundVar>(term.value)) {
            const int index = std::get<BoundVar>(term.value).index;
            if (index >= 0 && static_cast<std::size_t>(index) < env.size())
                return forceNeed(env[static_cast<std::size_t>(index)]);

            return std::make_shared<NeedValue>(NeedValue{NeedValue::BoundLevel{level - 1 - index}});
        }

        if (std::holds_alternative<FreeVar>(term.value)) {
            return std::make_shared<NeedValue>(NeedValue{std::get<FreeVar>(term.value)});
        }

        if (std::holds_alternative<Lambda>(term.value)) {
            const auto& lambda = std::get<Lambda>(term.value);
            return std::make_shared<NeedValue>(NeedValue{NeedValue::Closure{*lambda.body, env}});
        }

        if (std::holds_alternative<Application>(term.value)) {
            const auto& application = std::get<Application>(term.value);
            auto function = evalNeed(*application.function, env, level);

            if (auto* closure = std::get_if<NeedValue::Closure>(&function->value)) {
                // The argument is not evaluated here; all references to this
                // parameter in the closure environment force the same thunk.
                auto argument = std::make_shared<NeedThunk>(*application.argument, env, level);
                NeedEnvironment bodyEnv = closure->environment;
                bodyEnv.insert(bodyEnv.begin(), std::move(argument));
                return evalNeed(closure->body, bodyEnv, level);
            }

            auto argument = std::make_shared<NeedThunk>(*application.argument, env, level);
            return std::make_shared<NeedValue>(
                NeedValue{NeedValue::NeutralApplication{std::move(function), std::move(argument)}});
        }

        if (std::holds_alternative<Macro>(term.value)) {
            const std::string& name = std::get<Macro>(term.value).name;
            auto it = environment.find(name);
            if (it == environment.end())
                throw std::runtime_error("undefined macro '$" + name + "'. Define it with a '$" +
                                         name + " = ...;' declaration or include its .lbh header.");
            return evalNeed(it->second, {}, 0);
        }

        if (std::holds_alternative<Io>(term.value)) {
            const Io& io = std::get<Io>(term.value);
            if (io.thirdArgument && io.function != "writeFile") {
                throw std::runtime_error("@" + io.function +
                                         " accepts at most two arguments; a third argument is only "
                                         "valid for @writeFile.");
            }
            if (io.function == "writeTerm")
                return handleWriteTerm(io, env, level);
            if (io.function == "writeMacro")
                return handleWriteMacro(io, env, level);
            if (io.function == "writeInt")
                return handleWriteInt(io, env, level);
            if (io.function == "writeChar")
                return handleWriteChar(io, env, level);
            if (io.function == "readChar")
                return handleReadChar(io, env, level);
            if (io.function == "readInt")
                return handleReadInt(io, env, level);
            if (io.function == "readFile")
                return handleReadFile(io, env, level);
            if (io.function == "writeFile")
                return handleWriteFile(io, env, level);

            throw std::runtime_error(
                "unknown IO operation '@" + io.function +
                "'. Supported operations include readInt, readChar, readFile, writeInt, writeChar, "
                "writeFile, writeTerm, and writeMacro.");
        }

        throw std::runtime_error("the evaluator encountered an AST node it does not recognize.");
    } catch (const EvaluationError&) {
        throw;
    } catch (const std::exception& error) {
        throw EvaluationError(describeEvaluationError(term.location, error.what()));
    }
}

Term Evaluator::quoteNeed(const std::shared_ptr<NeedValue>& value, int depth) {
    /** Describes one step in the iterative normal-form reconstruction. */
    enum class TaskKind {
        Visit,           ///< Visit a runtime value.
        BuildLambda,     ///< Wrap the most recent result in a lambda.
        BuildApplication ///< Combine the most recent function and argument results.
    };

    /** Carries one pending traversal or AST-construction operation. */
    struct Task {
        TaskKind kind;                    ///< The operation to perform.
        std::shared_ptr<NeedValue> value; ///< The runtime value being reified.
        int depth;                        ///< Binder depth for the reconstructed term.
    };

    // Applications such as Church numerals can have thousands of nested
    // nodes; an explicit work stack avoids using the C++ call stack for them.
    std::vector<Task> tasks{{TaskKind::Visit, value, depth}};
    std::vector<Term> results;

    while (!tasks.empty()) {
        Task task = std::move(tasks.back());
        tasks.pop_back();

        if (task.kind == TaskKind::BuildLambda) {
            Term normal = makeLambda(std::move(results.back()));
            results.pop_back();
            task.value->quotedForms.insert_or_assign(task.depth, normal);
            results.push_back(std::move(normal));
            continue;
        }

        if (task.kind == TaskKind::BuildApplication) {
            Term argument = std::move(results.back());
            results.pop_back();
            Term function = std::move(results.back());
            results.pop_back();
            Term normal = makeApplication(std::move(function), std::move(argument));
            task.value->quotedForms.insert_or_assign(task.depth, normal);
            results.push_back(std::move(normal));
            continue;
        }

        auto cached = task.value->quotedForms.find(task.depth);
        if (cached != task.value->quotedForms.end()) {
            results.push_back(cached->second);
            continue;
        }

        if (auto* closure = std::get_if<NeedValue::Closure>(&task.value->value)) {
            // Reify a closure by giving its binder a fresh neutral level.
            auto binder = std::make_shared<NeedValue>(NeedValue{NeedValue::BoundLevel{task.depth}});
            NeedEnvironment bodyEnv = closure->environment;
            bodyEnv.insert(bodyEnv.begin(),
                           std::make_shared<NeedThunk>(std::move(binder), task.depth + 1));
            auto body = evalNeed(closure->body, bodyEnv, task.depth + 1);
            tasks.push_back({TaskKind::BuildLambda, task.value, task.depth});
            tasks.push_back({TaskKind::Visit, std::move(body), task.depth + 1});
            continue;
        }

        if (auto* bound = std::get_if<NeedValue::BoundLevel>(&task.value->value)) {
            Term normal = makeBoundVar(task.depth - 1 - bound->level);
            task.value->quotedForms.insert_or_assign(task.depth, normal);
            results.push_back(std::move(normal));
            continue;
        }

        if (auto* free = std::get_if<FreeVar>(&task.value->value)) {
            Term normal = makeFreeVar(free->name);
            task.value->quotedForms.insert_or_assign(task.depth, normal);
            results.push_back(std::move(normal));
            continue;
        }

        auto& application = std::get<NeedValue::NeutralApplication>(task.value->value);
        auto argument = forceNeed(application.argument);
        tasks.push_back({TaskKind::BuildApplication, task.value, task.depth});
        tasks.push_back({TaskKind::Visit, std::move(argument), task.depth});
        tasks.push_back({TaskKind::Visit, application.function, task.depth});
    }

    return std::move(results.back());
}

Term Evaluator::evalImpl(const Term& term, bool full, bool callByValue) {
    // Keep the existing CBV evaluator, but route every non-CBV evaluation
    // through shared thunks so repeated arguments are reduced only once.
    if (!callByValue) {
        auto value = evalNeed(term, {}, 0);
        Term normal = quoteNeed(value, 0);
        return normal;
    }

    if (std::holds_alternative<BoundVar>(term.value))
        return term;
    if (std::holds_alternative<FreeVar>(term.value))
        return term;

    if (std::holds_alternative<Lambda>(term.value)) {
        const auto& lam = std::get<Lambda>(term.value);
        if (full) {
            return makeLambda(evalImpl(*lam.body, full, callByValue));
        }
        return term;
    }

    if (std::holds_alternative<Application>(term.value)) {
        const auto& app = std::get<Application>(term.value);

        Term function = evalImpl(*app.function, false, callByValue);

        Term argument;
        if (callByValue) {
            argument = evalImpl(*app.argument, full, callByValue);
        } else {
            argument = *app.argument;
        }

        if (std::holds_alternative<Lambda>(function.value)) {
            auto& lam = std::get<Lambda>(function.value);
            Term result = substituteBoundVariable(*lam.body, 0, argument);
            return evalImpl(result, full, callByValue);
        }

        return makeApplication(function, argument);
    }

    if (std::holds_alternative<Macro>(term.value)) {
        std::string name = std::get<Macro>(term.value).name;
        auto it = environment.find(name);
        if (it == environment.end())
            throw std::runtime_error("macro no definida: $" + name);
        return evalImpl(it->second, full, callByValue);
    }

    if (std::holds_alternative<Io>(term.value)) {
        Io io = std::get<Io>(term.value);
        if (io.thirdArgument && io.function != "writeFile") {
            throw std::runtime_error(
                "@" + io.function +
                " accepts at most two arguments; a third argument is only valid for @writeFile.");
        }

        if (io.function == "writeTerm")
            return handleWriteTerm(io, full, callByValue);
        if (io.function == "writeInt")
            return handleWriteInt(io, full, callByValue);
        if (io.function == "writeMacro")
            return handleWriteMacro(io, full, callByValue);
        if (io.function == "writeChar")
            return handleWriteChar(io, full, callByValue);

        if (io.function == "readChar")
            return handleReadChar(io, full, callByValue);
        if (io.function == "readInt")
            return handleReadInt(io, full, callByValue);
        if (io.function == "readFile")
            return handleReadFile(io, full, callByValue);
        if (io.function == "writeFile")
            return handleWriteFile(io, full, callByValue);

        throw std::runtime_error("IO desconocido: @" + io.function);
    }

    throw std::runtime_error("evalImpl: término no reconocido");
}

// Wrapper functions for different evaluation strategies
Term Evaluator::normalize(const Term& term) {
    return evalImpl(term, true, false);
}

Term Evaluator::eval(const Term& term) {
    return evalImpl(term, false, false);
}

Term Evaluator::eval(const Term& term, bool callByValue) {
    if (!callByValue)
        return eval(term);
    return evalImpl(term, true, true);
}

//---------------------------------------------
// Constructor and run
//---------------------------------------------

Evaluator::Evaluator(const Program& prog, std::istream& in) : program(prog), input(in) {
    for (const auto& def : program.definitions) {
        if (def.isMacro) {
            environment[def.name] = def.term;
        }
    }
}

Term Evaluator::run() {
    const Definition* entry = nullptr;
    for (const auto& def : program.definitions) {
        if (!def.isMacro) {
            if (entry)
                throw EvaluationError(describeEvaluationError(
                    def.location, "multiple executable definitions were found ('" + entry->name +
                                      "' and '" + def.name +
                                      "'). Keep exactly one executable entry definition."));
            entry = &def;
        }
    }
    if (!entry)
        throw EvaluationError(describeEvaluationError(
            {}, "No executable definition was found. Add exactly one non-macro entry definition, "
                "usually named 'main'."));

    return normalize(entry->term);
}