#include "../include/Evaluator.h"
#include <limits>
#include <utility>

Term Evaluator::handle_write_term(const IO& io, bool full, bool cbv) {
    if (!io.argument) throw std::runtime_error("writeTerm requires an argument");
    Term argument = normalize(*io.argument);
    std::cout << termToString(argument);
    
    if (!io.continuation) return evalImpl(argument, full, cbv );
    return evalImpl( makeApplication(*io.continuation, argument), full, cbv );
}

Term Evaluator::handle_write_macro(const IO& io, bool full, bool cbv){
    if (!io.argument) throw std::runtime_error("writeMacro requires an argument");
    
    Term argument = normalize(*io.argument);

    for (const auto& [name, term] : environment) {
        if (argument == term) {
            std::cout << name;

            if (!io.continuation) return argument;
            return evalImpl( makeApplication(*io.continuation, argument), full, cbv );
        }
    }
    
    throw std::runtime_error("writeMacro: no matching macro");
}

Term Evaluator::handle_write_int(const IO& io, bool full, bool cbv){
    if (!io.argument) throw std::runtime_error("writeInt requires an argument");

    
    Term argument = normalize(*io.argument);
    
    if (auto io_number = asNumber(argument)){
        std::cout << *io_number;

        if (!io.continuation) return argument;
        return evalImpl( makeApplication(*io.continuation, argument), full, cbv );
    } 
    throw std::runtime_error("writeInt: the argument is not a Church numeral");
}

Term Evaluator::handle_write_char(const IO& io, bool full, bool cbv){
    if (!io.argument) throw std::runtime_error("writeChar requires an argument");
    Term argument =  normalize(*io.argument);
    if (auto io_number = asNumber(argument)) {
        char io_char = static_cast<char>(*io_number);
        std::cout << io_char;

        if (!io.continuation) return argument;
        return evalImpl( makeApplication(*io.continuation, argument), full, cbv );
    }
    throw std::runtime_error("writeChar: the argument is not a Church numeral");
}

Term Evaluator::handle_read_char(IO& io, bool full, bool cbv){

    if(io.argument && io.continuation)
        throw std::runtime_error("readChar can't behave 2 arguments");

    //The "argument" here really should be the continuation
    // so we swap them (check Parser::parseIO() for more info)
    if (io.argument) std::swap(io.argument, io.continuation);

    char c;
    if (!(input >> c)) throw std::runtime_error("readChar: no input available");
    input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    auto io_char = makeNumber(static_cast<int>(c));

    if (!io.continuation) return io_char;
    return evalImpl( makeApplication(*io.continuation, io_char), full, cbv );
}

Term Evaluator::handle_read_int(IO& io, bool full, bool cbv){

    if(io.argument && io.continuation)
        throw std::runtime_error("readInt can't behave 2 arguments");

    //The "argument" here really should be the continuation
    // so we swap them (check Parser::parseIO() for more info)
    if (io.argument) std::swap(io.argument, io.continuation);

    std::string input_str;
    if (!(input >> input_str)) throw std::runtime_error("readInt: no input available");
    input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    try {
        auto io_number = makeNumber(std::stoi(input_str));
        
        if (!io.continuation) return io_number;
        return evalImpl( makeApplication(*io.continuation, io_number), full, cbv );

    } catch (const std::invalid_argument&) {
        throw std::runtime_error("readInt: invalid integer input");
    } catch (const std::out_of_range&) {
        throw std::runtime_error("readInt: integer out of range");
    }
}