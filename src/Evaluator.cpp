#include "../include/Evaluator.h"

/**
TODO LIST

-replace Call-By-Name for Call-By-Need
-Imports
-STD
-REPL
-File input
-Better error handling
-de bruijn indexes

*/


//---------------------------------------------
// Helper functions
//---------------------------------------------
Term Evaluator::open(const Term& t, int k, const Term& u) {
    if (std::holds_alternative<BoundVar>(t.value)) {
        int i = std::get<BoundVar>(t.value).index;
        return (i == k) ? u : t;
    }
    if (std::holds_alternative<FreeVar>(t.value)) return t;
    if (std::holds_alternative<Macro>(t.value))   return t;
    if (std::holds_alternative<Application>(t.value)) {
        auto& app = std::get<Application>(t.value);
        return makeApplication(open(*app.function, k, u), open(*app.argument, k, u));
    }
    if (std::holds_alternative<Lambda>(t.value)) {
        return makeLambda(open(*std::get<Lambda>(t.value).body, k + 1, u));
    }
    if (std::holds_alternative<IO>(t.value)) {
        auto& io = std::get<IO>(t.value);
        IO new_io = io;
        if (io.argument)     new_io.argument     = std::make_shared<Term>(open(*io.argument, k, u));
        if (io.continuation) new_io.continuation = std::make_shared<Term>(open(*io.continuation, k, u));
        return Term{new_io};
    }
    return t;
}

Term Evaluator::subst_fvar(const Term& t, const std::string& x, const Term& u) {
    if (std::holds_alternative<BoundVar>(t.value)) return t;
    if (std::holds_alternative<FreeVar>(t.value)) {
        return std::get<FreeVar>(t.value).name == x ? u : t;
    }
    if (std::holds_alternative<Macro>(t.value)) return t;
    if (std::holds_alternative<Application>(t.value)) {
        auto& app = std::get<Application>(t.value);
        return makeApplication(subst_fvar(*app.function, x, u), subst_fvar(*app.argument, x, u));
    }
    if (std::holds_alternative<Lambda>(t.value))
        return makeLambda(subst_fvar(*std::get<Lambda>(t.value).body, x, u));
    if (std::holds_alternative<IO>(t.value)) { /* igual, sin shift */ }
    return t;
}

//---------------------------------------------
// Church encoding to number 
//---------------------------------------------

std::optional<int> Evaluator::asNumber(const Term& t) {
    Term normalized = evalImpl(t, true, true);
    
    if (!std::holds_alternative<Lambda>(normalized.value)) return std::nullopt;
    auto& lam_f = std::get<Lambda>(normalized.value);
    if (!std::holds_alternative<Lambda>(lam_f.body->value)) return std::nullopt;
    auto& lam_x = std::get<Lambda>(*lam_f.body);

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
        ++count;
        cur = app.argument.get();
    }
}

//---------------------------------------------
// Evaluation
//---------------------------------------------

Term Evaluator::evalImpl(const Term& term, bool full, bool cbv) {

    if (std::holds_alternative<Variable>(term.value)) return term;

    if (std::holds_alternative<Lambda>(term.value)) {
        const auto& lam = std::get<Lambda>(term.value);
        if (full) {
            return makeLambda(lam.parameter, evalImpl(*lam.body, full, cbv));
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
                throw std::runtime_error("múltiples puntos de entrada: '" + entry->name + "' y '" + def.name + "'");
            entry = &def;
        }
    }
    if(!entry)
        throw std::runtime_error("No main definition found in the program.");

    return normalize(entry->term);
}