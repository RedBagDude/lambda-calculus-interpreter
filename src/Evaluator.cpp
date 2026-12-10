#include "../include/Evaluator.h"
#include <iostream>
#include <limits>
#include <stdexcept>
#include <variant>

/**
TODO LIST

-give error with macro self-reference/recursion
-replacing terms with macro name
    -utility method to evaluate "equality" between two terms
    -...
-fix the interpreter syntax
-replace Call-By-Name for Call-By-Need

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

std::optional< std::map <std::string, std::string> > Evaluator::terms_are_equal(const Term& first, const Term& second) {
    
    if (std::holds_alternative<Lambda>(first.value) && std::holds_alternative<Lambda>(second.value)) {
        
        auto = terms_are_equal()

        //AQUÍ

    }
    
    return std::nullopt;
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

// asNumber: detecta Church numerals. Solo reduce cabezas (eval CBN, WHNF):
// el término puede llevar thunks de Z sin reducir en posiciones de argumento y
// un CBV completo los desplegaría sin fin.

std::optional<int> Evaluator::asNumber(const Term& t) {
    Term normalized = eval(t);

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
        Term node = eval(*cur);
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
    }
    throw std::runtime_error("substitute: término no reconocido");
}

//---------------------------------------------
// normalize: CBN, forma normal (no diverge con Z)
//---------------------------------------------
Term Evaluator::normalize(const Term& term) {
    if (std::holds_alternative<Number>(term.value)) return term;
    if (std::holds_alternative<Variable>(term.value)) return term;

    if (std::holds_alternative<Lambda>(term.value)) {
        auto& lam = std::get<Lambda>(term.value);
        return makeLambda(lam.parameter, normalize(*lam.body));
    }

    if (std::holds_alternative<Application>(term.value)) {
        // Orden normal: primero la cabeza a WHNF (CBN) y solo despues el cuerpo.
        // Si se normaliza el cuerpo de la lambda antes de aplicar el argumento,
        // el cuerpo de Z se normaliza con el argumento aun simbolico y la
        // recursion se desplega sin fin.

        Term head = eval(term);

        if (std::holds_alternative<Lambda>(head.value)) {
            auto& lam = std::get<Lambda>(head.value);
            return makeLambda(lam.parameter, normalize(*lam.body));
        }

        // Stuck: NO normalices el argumento (CBN), para no diverger con Z
        return head;
    }

    if (std::holds_alternative<IO>(term.value)) {
        auto& io = std::get<IO>(term.value);

        if (io.function == "writeTerm") {
            if (!io.argument) throw std::runtime_error("writeTerm requires an argument");
            Term val = normalize(*io.argument);
            std::cout << termToString(val) << "\n";
            return term;  // ya impreso: se devuelve la IO para no reimprimirla
        }

        if (io.function == "writeInt") {
            if (!io.argument) throw std::runtime_error("writeInt requires an argument");
            Term val = normalize(*io.argument);
            // asNumber cuenta la cabeza del numeral (CBN): no toca los thunks de Z
            if (auto n = asNumber(val)) {
                std::cout << *n << "\n";
            } else throw std::runtime_error("writeInt: the argument is not a Church numeral");
            return term;  // ya impreso: se devuelve la IO para no reimprimirla
        }

        if (io.function == "readInt") {
            std::string input_str;
            if (!(input >> input_str)) throw std::runtime_error("readInt: no input available");
            input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            try {
                return makeNumber(std::stoi(input_str));
            } catch (const std::invalid_argument&) {
                throw std::runtime_error("readInt: invalid integer input");
            } catch (const std::out_of_range&) {
                throw std::runtime_error("readInt: integer out of range");
            }
        }

        throw std::runtime_error("IO desconocido: @" + io.function);
    }

    if (std::holds_alternative<Macro>(term.value)) {
        std::string name = std::get<Macro>(term.value).name;
        auto it = environment.find(name);
        if (it == environment.end())
            throw std::runtime_error("macro no definida: $" + name);
        return normalize(it->second);
    }

    throw std::runtime_error("normalize: término no reconocido");
}

//---------------------------------------------
// eval: CBN (WHNF)
//---------------------------------------------

Term Evaluator::eval(const Term& term) {
    if (std::holds_alternative<Number>(term.value)) return term;
    if (std::holds_alternative<Variable>(term.value)) return term;
    if (std::holds_alternative<Lambda>(term.value)) return term;

    if (std::holds_alternative<Application>(term.value)) {
        auto& app = std::get<Application>(term.value);
        Term function = eval(*app.function);

        if (std::holds_alternative<Lambda>(function.value)) {
            auto& lam = std::get<Lambda>(function.value);
            // @readInt se lee UNA vez: Z duplica el argumento al sustituir y sin
            // esto cada copia volveria a leer de stdin.
            Term argument = std::holds_alternative<IO>(app.argument->value) ? eval(*app.argument) : *app.argument;
            Term result = substitute(*lam.body, lam.parameter, argument);
            return eval(result);
        }
        else if (std::holds_alternative<Number>(function.value)) {
            int n = std::get<Number>(function.value).value;
            Term church = churchOf(n);
            auto& lam = std::get<Lambda>(church.value);
            Term argument = std::holds_alternative<IO>(app.argument->value) ? eval(*app.argument) : *app.argument;
            Term result = substitute(*lam.body, lam.parameter, argument);
            return eval(result);
        }

        return makeApplication(function, *app.argument);
    }

    if (std::holds_alternative<IO>(term.value)) {
        auto& io = std::get<IO>(term.value);

        if (io.function == "writeTerm") {
            if (!io.argument) throw std::runtime_error("writeTerm requires an argument");
            Term val = normalize(*io.argument);
            std::cout << termToString(val) << "\n";
            return term;  // ya impreso: se devuelve la IO para no reimprimirla
        }

        if (io.function == "writeInt") {
            if (!io.argument) throw std::runtime_error("writeInt requires an argument");
            Term val = normalize(*io.argument);
            // asNumber cuenta la cabeza del numeral (CBN): no toca los thunks de Z
            if (auto n = asNumber(val)) {
                std::cout << *n << "\n";
            } else throw std::runtime_error("writeInt: the argument is not a Church numeral");
            return term;  // ya impreso: se devuelve la IO para no reimprimirla
        }

        if (io.function == "readInt") {
            std::string input_str;
            if (!(input >> input_str)) throw std::runtime_error("readInt: no input available");
            input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            try {
                return makeNumber(std::stoi(input_str));
            } catch (const std::invalid_argument&) {
                throw std::runtime_error("readInt: invalid integer input");
            } catch (const std::out_of_range&) {
                throw std::runtime_error("readInt: integer out of range");
            }
        }

        throw std::runtime_error("IO desconocido: @" + io.function);
    }

    if (std::holds_alternative<Macro>(term.value)) {
        std::string name = std::get<Macro>(term.value).name;
        auto it = environment.find(name);
        if (it == environment.end())
            throw std::runtime_error("macro no definida: $" + name);
        return eval(it->second);
    }

    throw std::runtime_error("eval: término no reconocido");
}

//---------------------------------------------
// eval con CBV (solo para asNumber, sobre términos sin Z)
//---------------------------------------------

Term Evaluator::eval(const Term& term, bool CBV) {
    if (!CBV) return eval(term);

    if (std::holds_alternative<Number>(term.value)) return term;
    if (std::holds_alternative<Variable>(term.value)) return term;

    if (std::holds_alternative<Lambda>(term.value)) {
        auto& lam = std::get<Lambda>(term.value);
        return makeLambda(lam.parameter, eval(*lam.body, CBV));
    }

    if (std::holds_alternative<Application>(term.value)) {
        auto& app = std::get<Application>(term.value);
        Term function = eval(*app.function, CBV);
        Term argument = eval(*app.argument, CBV);

        if (std::holds_alternative<Lambda>(function.value)) {
            auto& lam = std::get<Lambda>(function.value);
            Term result = substitute(*lam.body, lam.parameter, argument);
            return eval(result, CBV);
        }
        else if (std::holds_alternative<Number>(function.value)) {
            int n = std::get<Number>(function.value).value;
            Term church = churchOf(n);
            auto& lam = std::get<Lambda>(church.value);
            Term result = substitute(*lam.body, lam.parameter, argument);
            return eval(result, CBV);
        }

        return makeApplication(function, argument);
    }

    if (std::holds_alternative<Macro>(term.value)) {
        std::string name = std::get<Macro>(term.value).name;
        auto it = environment.find(name);
        if (it == environment.end())
            throw std::runtime_error("macro no definida: $" + name);
        return eval(it->second, CBV);
    }

    if (std::holds_alternative<IO>(term.value)) {
        return eval(term);
    }

    throw std::runtime_error("eval(CBV): término no reconocido");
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

    // normalize (CBN), no diverge con Z
    return normalize(entry->term);
}