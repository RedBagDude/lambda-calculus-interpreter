#include "../include/Evaluator.h"
#include <limits>

Term Evaluator::handle_write_term(const IO& io) {
    if (!io.argument) throw std::runtime_error("writeTerm requires an argument");
    Term val = normalize(*io.argument);
    std::cout << termToString(val) << "\n";
    return val;
}

Term Evaluator::handle_write_macro(const IO& io){
    if (!io.argument) throw std::runtime_error("writeMacro requires an argument");
    
    Term val = normalize(*io.argument);

    if (std::holds_alternative<Macro>(io.argument->value)) {
        std::cout << std::get<Macro>(io.argument->value).name;
        return val;
    }

    for (const auto& [name, term] : environment) {
        if (alpha_eq(val, term)) {
            std::cout << name << "\n";
            return val;
        }
    }
    return val;
}
Term Evaluator::handle_write_int(const IO& io){
    if (!io.argument) throw std::runtime_error("writeInt requires an argument");
    Term val =  normalize(*io.argument);
    if (auto n = asNumber(val)) std::cout << *n << "\n";
    else throw std::runtime_error("writeInt: the argument is not a Church numeral");
    
    return val;
}

Term Evaluator::handle_write_char(const IO& io){
    if (!io.argument) throw std::runtime_error("writeChar requires an argument");
    Term val =  normalize(*io.argument);
    if (auto n = asNumber(val)) {
        char c = static_cast<char>(*n);
        std::cout << c << "\n";
    }
    else throw std::runtime_error("writeChar: the argument is not a Church numeral");
    
    return val;
}

Term Evaluator::handle_read_char(){
    char c;
    if (!(input >> c)) throw std::runtime_error("readChar: no input available");
    input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    return makeNumber(static_cast<int>(c));
}

Term Evaluator::handle_read_int(){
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