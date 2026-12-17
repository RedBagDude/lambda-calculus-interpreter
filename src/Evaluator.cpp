#include "../include/Evaluator.h"
#include <limits>
#include <variant>
#include <utility>
#include <sstream>
#include <fstream>
#include <iterator>

namespace {

class EvaluationError : public std::runtime_error {
public:
    explicit EvaluationError(const std::string& message) : std::runtime_error(message) {}
};

std::string describe_evaluation_error(const SourceLocation& location, const std::string& message) {
    std::ostringstream result;
    result << "Evaluation error";
    if (!location.definition_name.empty()) {
        result << " in definition '" << location.definition_name << "'";
    }
    if (!location.source_name.empty()) {
        result << " in '" << location.source_name << "'";
    }
    if (location.valid()) {
        result << " at line " << location.line << ", column " << location.column;
    }
    result << ": " << message;
    return result.str();
}
}


//---------------------------------------------
// Helper functions
//---------------------------------------------
Term Evaluator::open(const Term& t, int k, const Term& u) {
    auto lift = [&](auto&& self, const Term& term, int amount, int cutoff) -> Term {
        if (amount == 0) return term;

        if (std::holds_alternative<BoundVar>(term.value)) {
            int index = std::get<BoundVar>(term.value).index;
            return makeBoundVar(index >= cutoff ? index + amount : index);
        }
        if (std::holds_alternative<Application>(term.value)) {
            const auto& app = std::get<Application>(term.value);
            return makeApplication(
                self(self, *app.function, amount, cutoff),
                self(self, *app.argument, amount, cutoff)
            );
        }
        if (std::holds_alternative<Lambda>(term.value)) {
            return makeLambda(self(
                self, *std::get<Lambda>(term.value).body, amount, cutoff + 1
            ));
        }
        if (std::holds_alternative<IO>(term.value)) {
            IO io = std::get<IO>(term.value);
            if (io.argument) {
                io.argument = std::make_shared<Term>(
                    self(self, *io.argument, amount, cutoff)
                );
            }
            if (io.continuation) {
                io.continuation = std::make_shared<Term>(
                    self(self, *io.continuation, amount, cutoff)
                );
            }
            if (io.third_argument) {
                io.third_argument = std::make_shared<Term>(
                    self(self, *io.third_argument, amount, cutoff)
                );
            }
            return Term{io};
        }
        return term;
    };

    auto openRec = [&](auto&& self, const Term& term, int depth) -> Term {
        if (std::holds_alternative<BoundVar>(term.value)) {
            int index = std::get<BoundVar>(term.value).index;
            int target = k + depth;
            if (index == target) return lift(lift, u, depth, 0);
            if (index > target) return makeBoundVar(index - 1);
            return term;
        }
        if (std::holds_alternative<FreeVar>(term.value)) return term;
        if (std::holds_alternative<Macro>(term.value)) return term;
        if (std::holds_alternative<Application>(term.value)) {
            const auto& app = std::get<Application>(term.value);
            return makeApplication(
                self(self, *app.function, depth),
                self(self, *app.argument, depth)
            );
        }
        if (std::holds_alternative<Lambda>(term.value)) {
            return makeLambda(self(
                self, *std::get<Lambda>(term.value).body, depth + 1
            ));
        }
        if (std::holds_alternative<IO>(term.value)) {
            IO io = std::get<IO>(term.value);
            if (io.argument) {
                io.argument = std::make_shared<Term>(
                    self(self, *io.argument, depth)
                );
            }
            if (io.continuation) {
                io.continuation = std::make_shared<Term>(
                    self(self, *io.continuation, depth)
                );
            }
            if (io.third_argument) {
                io.third_argument = std::make_shared<Term>(
                    self(self, *io.third_argument, depth)
                );
            }
            return Term{io};
        }
        return term;
    };

    return openRec(openRec, t, 0);
}

Term Evaluator::subst_fvar(const Term& t, const std::string& x, const Term& u) {
    if (std::holds_alternative<BoundVar>(t.value)) return t;

    if (std::holds_alternative<FreeVar>(t.value)) {
        return std::get<FreeVar>(t.value).name == x ? u : t;
    }

    if (std::holds_alternative<Macro>(t.value)) return t;

    if (std::holds_alternative<Application>(t.value)) {
        auto& app = std::get<Application>(t.value);
        return makeApplication(
            subst_fvar(*app.function, x, u),
            subst_fvar(*app.argument, x, u)
        );
    }

    if (std::holds_alternative<Lambda>(t.value)) {
        return makeLambda(
            subst_fvar(*std::get<Lambda>(t.value).body, x, u)
        );
    }

    if (std::holds_alternative<IO>(t.value)) {
        IO io = std::get<IO>(t.value);

        if (io.argument) {
            io.argument = std::make_shared<Term>(
                subst_fvar(*io.argument, x, u)
            );
        }

        if (io.continuation) {
            io.continuation = std::make_shared<Term>(
                subst_fvar(*io.continuation, x, u)
            );
        }
        if (io.third_argument) {
            io.third_argument = std::make_shared<Term>(
                subst_fvar(*io.third_argument, x, u)
            );
        }

        return Term{io};
    }

    return t;
}

//---------------------------------------------
// Church encoding to number 
//---------------------------------------------

std::optional<int> Evaluator::asNumber(const Term& t) {
    if (!std::holds_alternative<Lambda>(t.value)) return std::nullopt;
    const Lambda& lam_f = std::get<Lambda>(t.value);
    if (!lam_f.body || !std::holds_alternative<Lambda>(lam_f.body->value)) return std::nullopt;
    const Lambda& lam_x = std::get<Lambda>(lam_f.body->value);

    const Term* cur = lam_x.body.get();
    int count = 0;
    while (true) {
        if (std::holds_alternative<BoundVar>(cur->value)) {
            return std::get<BoundVar>(cur->value).index == 0
                ? std::optional<int>(count)
                : std::nullopt;
        }
        if (!std::holds_alternative<Application>(cur->value)) return std::nullopt;
        auto& app = std::get<Application>(cur->value);
        if (!std::holds_alternative<BoundVar>(app.function->value)) return std::nullopt;
        if (std::get<BoundVar>(app.function->value).index != 1) return std::nullopt;
        if (count == std::numeric_limits<int>::max()) return std::nullopt;
        ++count;
        cur = app.argument.get();
    }
}

std::vector<int> Evaluator::asNumberList(const Term& term) {
    std::vector<int> values;
    if (!std::holds_alternative<Lambda>(term.value)) {
        throw std::runtime_error("expected a Church-encoded list beginning with two lambdas.");
    }
    const Term* inner_lambda = std::get<Lambda>(term.value).body.get();
    if (!inner_lambda || !std::holds_alternative<Lambda>(inner_lambda->value)) {
        throw std::runtime_error("expected a Church-encoded list beginning with two lambdas.");
    }

    const Term* body = std::get<Lambda>(inner_lambda->value).body.get();
    while (body) {
        if (std::holds_alternative<BoundVar>(body->value)
            && std::get<BoundVar>(body->value).index == 0) {
            return values;
        }

        if (!std::holds_alternative<Application>(body->value)) {
            throw std::runtime_error("malformed Church list: expected a cell or the empty-list value.");
        }
        const Application& apply_tail = std::get<Application>(body->value);
        if (!apply_tail.function || !std::holds_alternative<Application>(apply_tail.function->value)) {
            throw std::runtime_error("malformed Church list cell: expected the constructor applied to an element.");
        }
        const Application& apply_element = std::get<Application>(apply_tail.function->value);
        if (!apply_element.function
            || !std::holds_alternative<BoundVar>(apply_element.function->value)
            || std::get<BoundVar>(apply_element.function->value).index != 1) {
            throw std::runtime_error(
                "malformed Church list cell: expected the current list constructor."
            );
        }

        if (!apply_element.argument) {
            throw std::runtime_error("malformed Church list cell: the element is missing.");
        }
        const std::optional<int> value = asNumber(*apply_element.argument);
        if (!value) {
            throw std::runtime_error(
                "the Church list contains an element that is not a Church numeral."
            );
        }
        values.push_back(*value);
        body = apply_tail.argument.get();
    }
    throw std::runtime_error("malformed Church list: the tail is missing.");
}

//---------------------------------------------
// Evaluation
//---------------------------------------------

struct Evaluator::NeedValue {
    // Runtime values stay separate from the source AST: lambdas are closures,
    // and neutral applications keep their arguments suspended.
    struct Closure {
        Term body;
        NeedEnvironment environment;
    };

    struct BoundLevel {
        int level;
    };

    struct NeutralApplication {
        std::shared_ptr<NeedValue> function;
        std::shared_ptr<NeedThunk> argument;
    };

    std::variant<Closure, BoundLevel, FreeVar, NeutralApplication> value;
    std::map<int, Term> quotedForms;

    template <typename T>
    explicit NeedValue(T value) : value(std::move(value)) {}
};

struct Evaluator::NeedThunk {
    // A thunk closes over the environment where its argument was supplied.
    // Its cached value is the weak-head result shared by every use of it.
    Term expression;
    NeedEnvironment environment;
    std::shared_ptr<NeedValue> cached;
    int level;
    bool evaluating = false;

    NeedThunk(const Term& expression, const NeedEnvironment& environment, int level)
        : expression(expression), environment(environment), level(level) {}

    NeedThunk(std::shared_ptr<NeedValue> cached, int level)
        : expression(makeBoundVar(0)), cached(std::move(cached)), level(level) {}
};

std::shared_ptr<Evaluator::NeedValue> Evaluator::forceNeed(
    const std::shared_ptr<NeedThunk>& thunk) {
    if (thunk->cached) return thunk->cached;
    // Detect a self-demanding thunk instead of recursing indefinitely.
    if (thunk->evaluating)
        throw std::runtime_error(
            "a lazy argument demanded itself while it was already being evaluated; "
            "this usually indicates a non-terminating recursive term."
        );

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

std::shared_ptr<Evaluator::NeedValue> Evaluator::evalNeed(
    const Term& term, const NeedEnvironment& env, int level) {
    try {
    if (std::holds_alternative<BoundVar>(term.value)) {
        const int index = std::get<BoundVar>(term.value).index;
        if (index >= 0 && static_cast<std::size_t>(index) < env.size())
            return forceNeed(env[static_cast<std::size_t>(index)]);

        return std::make_shared<NeedValue>(
            NeedValue{NeedValue::BoundLevel{level - 1 - index}}
        );
    }

    if (std::holds_alternative<FreeVar>(term.value)) {
        return std::make_shared<NeedValue>(
            NeedValue{std::get<FreeVar>(term.value)}
        );
    }

    if (std::holds_alternative<Lambda>(term.value)) {
        const auto& lambda = std::get<Lambda>(term.value);
        return std::make_shared<NeedValue>(
            NeedValue{NeedValue::Closure{*lambda.body, env}}
        );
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
            NeedValue{NeedValue::NeutralApplication{std::move(function), std::move(argument)}}
        );
    }

    if (std::holds_alternative<Macro>(term.value)) {
        const std::string& name = std::get<Macro>(term.value).name;
        auto it = environment.find(name);
        if (it == environment.end())
            throw std::runtime_error(
                "undefined macro '$" + name
                + "'. Define it with a '$" + name + " = ...;' declaration or include its .lbh header."
            );
        return evalNeed(it->second, {}, 0);
    }

    if (std::holds_alternative<IO>(term.value)) {
        const IO& io = std::get<IO>(term.value);
        if (io.third_argument && io.function != "writeFile") {
            throw std::runtime_error(
                "@" + io.function + " accepts at most two arguments; a third argument is only valid for @writeFile."
            );
        }
        if (io.function == "writeTerm") return handle_write_term(io, env, level);
        if (io.function == "writeMacro") return handle_write_macro(io, env, level);
        if (io.function == "writeInt") return handle_write_int(io, env, level);
        if (io.function == "writeChar") return handle_write_char(io, env, level);
        if (io.function == "readChar") return handle_read_char(io, env, level);
        if (io.function == "readInt") return handle_read_int(io, env, level);
        if (io.function == "readFile") return handle_read_file(io, env, level);
        if (io.function == "writeFile") return handle_write_file(io, env, level);

        throw std::runtime_error(
            "unknown IO operation '@" + io.function
            + "'. Supported operations include readInt, readChar, readFile, writeInt, writeChar, "
              "writeFile, writeTerm, and writeMacro."
        );
    }

    throw std::runtime_error("the evaluator encountered an AST node it does not recognize.");
    } catch (const EvaluationError&) {
        throw;
    } catch (const std::exception& error) {
        throw EvaluationError(describe_evaluation_error(term.location, error.what()));
    }
}

Term Evaluator::quoteNeed(const std::shared_ptr<NeedValue>& value, int depth) {
    enum class TaskKind { Visit, BuildLambda, BuildApplication };
    struct Task {
        TaskKind kind;
        std::shared_ptr<NeedValue> value;
        int depth;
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
            auto binder = std::make_shared<NeedValue>(
                NeedValue{NeedValue::BoundLevel{task.depth}}
            );
            NeedEnvironment bodyEnv = closure->environment;
            bodyEnv.insert(
                bodyEnv.begin(),
                std::make_shared<NeedThunk>(std::move(binder), task.depth + 1)
            );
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

Term Evaluator::evalImpl(const Term& term, bool full, bool cbv) {
    // Keep the existing CBV evaluator, but route every non-CBV evaluation
    // through shared thunks so repeated arguments are reduced only once.
    if (!cbv) {
        auto value = evalNeed(term, {}, 0);
        Term normal = quoteNeed(value, 0);
        return normal;
    }

    if (std::holds_alternative<BoundVar>(term.value)) return term;
    if (std::holds_alternative<FreeVar>(term.value)) return term;

    if (std::holds_alternative<Lambda>(term.value)) {
        const auto& lam = std::get<Lambda>(term.value);
        if (full) {
            return makeLambda(evalImpl(*lam.body, full, cbv));
        }
        return term;
    }

    if (std::holds_alternative<Application>(term.value)) {
        const auto& app = std::get<Application>(term.value);

        Term function = evalImpl(*app.function, false, cbv);

        Term argument;
        if (cbv) {
            argument = evalImpl(*app.argument, full, cbv);
        } else {
            argument = *app.argument;
        }

        if (std::holds_alternative<Lambda>(function.value)) {
            auto& lam = std::get<Lambda>(function.value);
            Term result = open(*lam.body, 0, argument);
            return evalImpl(result, full, cbv);
        }

        return makeApplication(function, argument);
    }

    if (std::holds_alternative<Macro>(term.value)) {
        std::string name = std::get<Macro>(term.value).name;
        auto it = environment.find(name);
        if (it == environment.end())
            throw std::runtime_error("macro no definida: $" + name);
        return evalImpl(it->second, full, cbv);
    }

    if (std::holds_alternative<IO>(term.value)) {
        IO io = std::get<IO>(term.value);
        if (io.third_argument && io.function != "writeFile") {
            throw std::runtime_error(
                "@" + io.function + " accepts at most two arguments; a third argument is only valid for @writeFile."
            );
        }

        if (io.function == "writeTerm")
            return handle_write_term(io, full, cbv);
        if (io.function == "writeInt")
            return handle_write_int(io, full, cbv);
        if (io.function == "writeMacro")
            return handle_write_macro(io, full, cbv);
        if (io.function == "writeChar")
            return handle_write_char(io, full, cbv);

        if (io.function == "readChar")
            return handle_read_char(io, full, cbv);
        if (io.function == "readInt")
            return handle_read_int(io, full, cbv);
        if (io.function == "readFile")
            return handle_read_file(io, full, cbv);
        if (io.function == "writeFile")
            return handle_write_file(io, full, cbv);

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

Term Evaluator::eval(const Term& term, bool CBV) {
    if (!CBV) return eval(term);
    return evalImpl(term, true, true); 
}

//---------------------------------------------
// Constructor and run
//---------------------------------------------

Evaluator::Evaluator(const Program& prog, std::istream& in)
    : program(prog), input(in) {
    for(const auto& def : program.definitions){
        if(def.isMacro){
            environment[def.name] = def.term;
        }
    }
}

Term Evaluator::run(){
    const Definition* entry = nullptr;
    for(const auto& def : program.definitions){
        if(!def.isMacro){
            if(entry)
                throw EvaluationError(describe_evaluation_error(
                    def.location,
                    "multiple executable definitions were found ('" + entry->name + "' and '"
                    + def.name + "'). Keep exactly one executable entry definition."
                ));
            entry = &def;
        }
    }
    if(!entry)
        throw std::runtime_error(
            "No executable definition was found. Add exactly one non-macro entry definition, usually named 'main'."
        );

    return normalize(entry->term);
}