#include "../include/Evaluator.h"
#include <fstream>
#include <iterator>
#include <limits>
#include <utility>

std::string Evaluator::asByteString(
    const Term& term, const std::string& role, bool is_path
) {
    const std::vector<int> numbers = asNumberList(term);
    std::string bytes;
    bytes.reserve(numbers.size());
    for (const int number : numbers) {
        if (number < 0 || number > 255) {
            throw std::runtime_error(
                role + " contains " + std::to_string(number)
                + ", which is outside the supported byte range 0..255."
            );
        }
        if (is_path && number == 0) {
            throw std::runtime_error(role + " cannot contain a NUL character.");
        }
        bytes.push_back(static_cast<char>(static_cast<unsigned char>(number)));
    }
    return bytes;
}

Term Evaluator::handle_read_file(const IO& io, bool full, bool cbv) {
    if (!io.argument) {
        throw std::runtime_error(
            "@readFile requires a path represented as a Church list of Church numerals."
        );
    }

    Term path_value = normalize(*io.argument);
    const std::string path = asByteString(path_value, "@readFile path", true);

    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("@readFile could not open '" + path + "'.");
    const std::string contents(
        (std::istreambuf_iterator<char>(file)),
        std::istreambuf_iterator<char>()
    );
    if (file.bad()) throw std::runtime_error("@readFile encountered an error while reading '" + path + "'.");

    std::vector<int> bytes;
    bytes.reserve(contents.size());
    for (const unsigned char byte : contents) bytes.push_back(byte);
    Term list = makeChurchList(bytes);

    if (!io.continuation) return evalImpl(list, full, cbv);
    return evalImpl(makeApplication(*io.continuation, std::move(list)), full, cbv);
}

Term Evaluator::handle_write_file(const IO& io, bool full, bool cbv) {
    if (!io.argument || !io.continuation) {
        throw std::runtime_error(
            "@writeFile requires a path and a Church list of Church numerals, "
            "with an optional third continuation."
        );
    }

    Term path_value = normalize(*io.argument);
    const std::string path = asByteString(path_value, "@writeFile path", true);

    Term list = normalize(*io.continuation);
    const std::string contents = asByteString(list, "@writeFile values", false);

    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) throw std::runtime_error("@writeFile could not open '" + path + "' for writing.");
    if (!contents.empty()) file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
    file.close();
    if (!file) throw std::runtime_error("@writeFile failed while writing '" + path + "'.");

    if (!io.third_argument) return evalImpl(list, full, cbv);
    return evalImpl(makeApplication(*io.third_argument, list), full, cbv);
}

std::shared_ptr<Evaluator::NeedValue> Evaluator::handle_read_file(
    const IO& io, const NeedEnvironment& env, int level
) {
    if (!io.argument) {
        throw std::runtime_error(
            "@readFile requires a path represented as a Church list of Church numerals."
        );
    }

    const Term path_value = quoteNeed(evalNeed(*io.argument, env, level), level);
    const std::string path = asByteString(path_value, "@readFile path", true);

    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("@readFile could not open '" + path + "'.");
    const std::string contents(
        (std::istreambuf_iterator<char>(file)),
        std::istreambuf_iterator<char>()
    );
    if (file.bad()) throw std::runtime_error("@readFile encountered an error while reading '" + path + "'.");

    std::vector<int> bytes;
    bytes.reserve(contents.size());
    for (const unsigned char byte : contents) bytes.push_back(byte);
    Term list = makeChurchList(bytes);

    return io.continuation
        ? evalNeed(makeApplication(*io.continuation, std::move(list)), env, level)
        : evalNeed(list, {}, 0);
}

std::shared_ptr<Evaluator::NeedValue> Evaluator::handle_write_file(
    const IO& io, const NeedEnvironment& env, int level
) {
    if (!io.argument || !io.continuation) {
        throw std::runtime_error(
            "@writeFile requires a path and a Church list of Church numerals, "
            "with an optional third continuation."
        );
    }

    const Term path_value = quoteNeed(evalNeed(*io.argument, env, level), level);
    const std::string path = asByteString(path_value, "@writeFile path", true);

    const Term list = quoteNeed(evalNeed(*io.continuation, env, level), level);
    const std::string contents = asByteString(list, "@writeFile values", false);

    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) throw std::runtime_error("@writeFile could not open '" + path + "' for writing.");
    if (!contents.empty()) file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
    file.close();
    if (!file) throw std::runtime_error("@writeFile failed while writing '" + path + "'.");

    return io.third_argument
        ? evalNeed(makeApplication(*io.third_argument, list), env, level)
        : evalNeed(list, {}, 0);
}

std::shared_ptr<Evaluator::NeedValue> Evaluator::handle_write_term(
    const IO& io, const NeedEnvironment& env, int level
) {
    if (!io.argument) throw std::runtime_error("writeTerm requires one term argument.");
    const auto value = evalNeed(*io.argument, env, level);
    const Term normal = quoteNeed(value, level);
    std::cout << termToString(normal);
    return io.continuation
        ? evalNeed(makeApplication(*io.continuation, normal), env, level)
        : value;
}

std::shared_ptr<Evaluator::NeedValue> Evaluator::handle_write_macro(
    const IO& io, const NeedEnvironment& env, int level
) {
    if (!io.argument) throw std::runtime_error("writeMacro requires one term argument.");
    const auto value = evalNeed(*io.argument, env, level);
    const Term normal = quoteNeed(value, level);
    for (const auto& [name, macro] : environment) {
        if (normal == macro) {
            std::cout << name;
            return io.continuation
                ? evalNeed(makeApplication(*io.continuation, normal), env, level)
                : value;
        }
    }
    throw std::runtime_error(
        "writeMacro could not find a macro whose definition is alpha-equivalent to the supplied term."
    );
}

std::shared_ptr<Evaluator::NeedValue> Evaluator::handle_write_int(
    const IO& io, const NeedEnvironment& env, int level
) {
    if (!io.argument) throw std::runtime_error("writeInt requires one argument.");
    const auto value = evalNeed(*io.argument, env, level);
    const Term normal = quoteNeed(value, level);
    const auto number = asNumber(normal);
    if (!number) {
        throw std::runtime_error(
            "writeInt expected a Church numeral, but the supplied term does not encode a number."
        );
    }
    std::cout << *number;
    return io.continuation
        ? evalNeed(makeApplication(*io.continuation, normal), env, level)
        : value;
}

std::shared_ptr<Evaluator::NeedValue> Evaluator::handle_write_char(
    const IO& io, const NeedEnvironment& env, int level
) {
    if (!io.argument) throw std::runtime_error("writeChar requires one argument.");
    const auto value = evalNeed(*io.argument, env, level);
    const Term normal = quoteNeed(value, level);
    const auto number = asNumber(normal);
    if (!number) {
        throw std::runtime_error(
            "writeChar expected a Church numeral, but the supplied term does not encode a number."
        );
    }
    std::cout << static_cast<char>(*number);
    return io.continuation
        ? evalNeed(makeApplication(*io.continuation, normal), env, level)
        : value;
}

std::shared_ptr<Evaluator::NeedValue> Evaluator::handle_read_char(
    const IO& io, const NeedEnvironment& env, int level
) {
    if (io.argument && io.continuation) {
        throw std::runtime_error("readChar accepts either one continuation or no arguments.");
    }
    char character;
    if (!(input >> character)) {
        throw std::runtime_error("readChar could not read a character because no input is available.");
    }
    input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    const Term value = makeNumber(static_cast<int>(character));
    const std::shared_ptr<Term> continuation = io.argument ? io.argument : io.continuation;
    return continuation
        ? evalNeed(makeApplication(*continuation, value), env, level)
        : evalNeed(value, env, level);
}

std::shared_ptr<Evaluator::NeedValue> Evaluator::handle_read_int(
    const IO& io, const NeedEnvironment& env, int level
) {
    if (io.argument && io.continuation) {
        throw std::runtime_error("readInt accepts either one continuation or no arguments.");
    }
    std::string input_text;
    if (!(input >> input_text)) {
        throw std::runtime_error("readInt could not read an integer because no input is available.");
    }
    input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');

    Term value;
    try {
        value = makeNumber(std::stoi(input_text));
    } catch (const std::invalid_argument&) {
        throw std::runtime_error(
            "readInt expected an integer, but the provided input contains invalid characters."
        );
    } catch (const std::out_of_range&) {
        throw std::runtime_error("readInt received an integer outside the supported range.");
    }

    const std::shared_ptr<Term> continuation = io.argument ? io.argument : io.continuation;
    return continuation
        ? evalNeed(makeApplication(*continuation, value), env, level)
        : evalNeed(value, env, level);
}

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

Term Evaluator::handle_read_char(const IO& io, bool full, bool cbv) {
    if (io.argument && io.continuation) {
        throw std::runtime_error("readChar accepts either one continuation or no arguments.");
    }

    char c;
    if (!(input >> c)) throw std::runtime_error("readChar: no input available");
    input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    const Term io_char = makeNumber(static_cast<int>(c));

    const std::shared_ptr<Term> continuation = io.argument ? io.argument : io.continuation;
    if (!continuation) return io_char;
    return evalImpl(makeApplication(*continuation, io_char), full, cbv);
}

Term Evaluator::handle_read_int(const IO& io, bool full, bool cbv) {
    if (io.argument && io.continuation) {
        throw std::runtime_error("readInt accepts either one continuation or no arguments.");
    }

    std::string input_str;
    if (!(input >> input_str)) throw std::runtime_error("readInt: no input available");
    input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    try {
        const Term io_number = makeNumber(std::stoi(input_str));
        const std::shared_ptr<Term> continuation = io.argument ? io.argument : io.continuation;
        if (!continuation) return io_number;
        return evalImpl(makeApplication(*continuation, io_number), full, cbv);
    } catch (const std::invalid_argument&) {
        throw std::runtime_error("readInt: invalid integer input");
    } catch (const std::out_of_range&) {
        throw std::runtime_error("readInt: integer out of range");
    }
}