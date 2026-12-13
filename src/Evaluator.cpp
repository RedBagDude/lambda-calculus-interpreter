#include "../include/Evaluator.h"

/**
TODO LIST

-replace Call-By-Name for Call-By-Need
-Imports
-STD
-REPL
-File input
-Better errors

*/


//---------------------------------------------
// Helper functions
//---------------------------------------------

std::set<std::string> Evaluator::freeVars(const Term& term){
    if ( std::holds_alternative<Variable>(term.value)) return { std::get<Variable>(term.value).name };
    else if ( std::holds_alternative<Number>(term.value)) return {};
    else if ( std::holds_alternative<Macro>(term.value)) return {};
    else if ( std::holds_alternative<Application>(term.value)){
        const auto& app = std::get<Application>(term.value);
        auto left = freeVars(*app.function);
        auto right = freeVars(*app.argument);
        left.insert(right.begin(), right.end());
        return left;
    }
    else if ( std::holds_alternative<Lambda>(term.value)){
        const auto& lam = std::get<Lambda>(term.value);
        auto body = freeVars(*lam.body);
        body.erase(lam.parameter);
        return body;
    }
    else{
        const auto& io = std::get<IO>(term.value);
        if(io.argument)return freeVars(*io.argument);
        else return {};
    }
}

std::string Evaluator::fresh_name(const std::string& base, const std::set<std::string>& used) {
    std::string candidate = base + "_";
    while (used.count(candidate)) {
        candidate += "_";
    }
    return candidate;
}

bool Evaluator::alpha_eq(const Term& t1, const Term& t2, std::map<std::string, std::string>& env) {
    /**
     * Verifies if two terms are alpha-equivalent
     */

    // Variable
    if (std::holds_alternative<Variable>(t1.value) &&
        std::holds_alternative<Variable>(t2.value)) {
        const auto& x = std::get<Variable>(t1.value).name;
        const auto& y = std::get<Variable>(t2.value).name;
        auto it = env.find(x);
        if (it != env.end()) return it->second == y;
        return x == y;
    }

    // Number
    if (std::holds_alternative<Number>(t1.value) &&
        std::holds_alternative<Number>(t2.value)) {
        return std::get<Number>(t1.value).value == std::get<Number>(t2.value).value;
    }

    //Number and Church numeral
    if ( (std::holds_alternative<Number>(t1.value) && std::holds_alternative<Lambda>(t2.value)) ||
         (std::holds_alternative<Lambda>(t1.value) && std::holds_alternative<Number>(t2.value)) ) {
        auto n1 = std::holds_alternative<Number>(t1.value) ? std::get<Number>(t1.value).value : asNumber(t1).value_or(-1);
        auto n2 = std::holds_alternative<Number>(t2.value) ? std::get<Number>(t2.value).value : asNumber(t2).value_or(-1);
        return n1 == n2;
    }

    // Macro
    if (std::holds_alternative<Macro>(t1.value) &&
        std::holds_alternative<Macro>(t2.value)) {
        return std::get<Macro>(t1.value).name == std::get<Macro>(t2.value).name;
    }

    // Application
    if (std::holds_alternative<Application>(t1.value) &&
        std::holds_alternative<Application>(t2.value)) {
        const auto& a1 = std::get<Application>(t1.value);
        const auto& a2 = std::get<Application>(t2.value);
        return alpha_eq(*a1.function, *a2.function, env) &&
               alpha_eq(*a1.argument, *a2.argument, env);
    }

    // Lambda
    if (std::holds_alternative<Lambda>(t1.value) &&
        std::holds_alternative<Lambda>(t2.value)) {
        const auto& l1 = std::get<Lambda>(t1.value);
        const auto& l2 = std::get<Lambda>(t2.value);

        // Save the current mapping for l1.parameter if it exists
        auto it = env.find(l1.parameter);
        bool had_previous = (it != env.end());
        std::string previous = had_previous ? it->second : "";

        env[l1.parameter] = l2.parameter;
        bool result = alpha_eq(*l1.body, *l2.body, env);

        // Restore the previous mapping if it existed, or remove it if it didn't
        if (had_previous) env[l1.parameter] = previous;
        else env.erase(l1.parameter);

        return result;
    }

    
    return false;
}

bool Evaluator::alpha_eq(const Term& t1, const Term& t2) {
    /**
     * Wrapper for alpha_eq with an empty environment
     */
    std::map<std::string, std::string> env;
    return alpha_eq(t1, t2, env);
}

//---------------------------------------------
// Number <-> Church encoding
//---------------------------------------------

Term Evaluator::churchOf(int n) {
    std::string f = "f_";
    std::string x = "x_";
    Term fv = makeVariable(f);
    Term body = makeVariable(x);
    for (int i = 0; i < n; ++i)
        body = makeApplication(fv, body);
    return makeLambda(f, makeLambda(x, body));
}

std::optional<int> Evaluator::asNumber(const Term& t) {
    Term normalized = eval(t, true);

    if (std::holds_alternative<Number>(normalized.value))
        return std::get<Number>(normalized.value).value;

    if (!std::holds_alternative<Lambda>(normalized.value)) return std::nullopt;
    auto& lam_f = std::get<Lambda>(normalized.value);
    if (!std::holds_alternative<Lambda>(lam_f.body->value)) return std::nullopt;
    auto& lam_x = std::get<Lambda>(lam_f.body->value);

    std::string f_name = lam_f.parameter;
    std::string x_name = lam_x.parameter;

    std::shared_ptr<Term> cur = lam_x.body;
    int count = 0;
    while (true) {
        Term node = *cur;
        if (std::holds_alternative<Variable>(node.value)) {
            auto& v = std::get<Variable>(node.value);
            return v.name == x_name ? std::optional<int>(count) : std::nullopt;
        }
        if (!std::holds_alternative<Application>(node.value)) return std::nullopt;
        auto& app = std::get<Application>(node.value);
        if (!std::holds_alternative<Variable>(app.function->value)) return std::nullopt;
        if (std::get<Variable>(app.function->value).name != f_name) return std::nullopt;
        ++count;
        cur = app.argument;
    }
}

//---------------------------------------------
// Substitution
//---------------------------------------------

Term Evaluator::substitute(const Term& body, std::string param, const Term& replace){
    if (std::holds_alternative<Variable>(body.value)){
        if (std::get<Variable>(body.value).name == param) return replace;
        else return body;
    }
    else if (std::holds_alternative<Number>(body.value) || std::holds_alternative<Macro>(body.value)) return body;
    else if (std::holds_alternative<Application>(body.value)){
        auto function = substitute(*std::get<Application>(body.value).function, param, replace);
        auto argument = substitute(*std::get<Application>(body.value).argument, param, replace);
        return makeApplication(function, argument);
    }
    else if (std::holds_alternative<Lambda>(body.value)){
        std::set<std::string> fv_repl = freeVars(replace);
        if (std::get<Lambda>(body.value).parameter == param) return body;
        else if (fv_repl.empty()) {
            auto newBody = substitute(*std::get<Lambda>(body.value).body, param, replace);
            return makeLambda(std::get<Lambda>(body.value).parameter, newBody);
        }
        else if (fv_repl.count(std::get<Lambda>(body.value).parameter) > 0){
            std::set<std::string> fv_body = freeVars(*std::get<Lambda>(body.value).body);
            fv_body.insert(fv_repl.begin(), fv_repl.end());
            std::string newParam = fresh_name(std::get<Lambda>(body.value).parameter, fv_body);
            auto newBody = substitute(*std::get<Lambda>(body.value).body, std::get<Lambda>(body.value).parameter, makeVariable(newParam));
            return makeLambda(newParam, substitute(newBody, param, replace));
        }else{
            auto newBody = substitute(*std::get<Lambda>(body.value).body, param, replace);
            return makeLambda(std::get<Lambda>(body.value).parameter, newBody);
        }
    }else if (std::holds_alternative<IO>(body.value)){
        // FIX: sustituir en el argumento y en la continuación del IO
        const auto& io = std::get<IO>(body.value);
        std::shared_ptr<Term> new_arg = io.argument
            ? std::make_shared<Term>(substitute(*io.argument, param, replace))
            : nullptr;
        std::shared_ptr<Term> new_cont = io.continuation
            ? std::make_shared<Term>(substitute(*io.continuation, param, replace))
            : nullptr;
        IO new_io = io;
        new_io.argument = new_arg;
        new_io.continuation = new_cont;
        return Term{new_io};
    } throw std::runtime_error("substitute: término no reconocido");
}

//---------------------------------------------
// Evaluation
//---------------------------------------------

Term Evaluator::evalImpl(const Term& term, bool full, bool cbv) {

    if (std::holds_alternative<Number>(term.value)) return term;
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
        Term function = evalImpl(*app.function, full, cbv);

        Term argument;
        if (cbv) {
            argument = evalImpl(*app.argument, full, cbv);
        } else {
            argument = *app.argument;
        }

        if (std::holds_alternative<Lambda>(function.value)) {
            auto& lam = std::get<Lambda>(function.value);
            Term result = substitute(*lam.body, lam.parameter, argument);
            return evalImpl(result, full, cbv);
        }
        else if (std::holds_alternative<Number>(function.value)) {
            int n = std::get<Number>(function.value).value;
            Term church = churchOf(n);
            auto& lam = std::get<Lambda>(church.value);
            Term result = substitute(*lam.body, lam.parameter, argument);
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