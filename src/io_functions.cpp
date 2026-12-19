#include "../include/Evaluator.h"
#include <fstream>
#include <iterator>
#include <limits>
#include <utility>

/** Decodes a Church-encoded byte list and validates path-specific constraints. */
std::string Evaluator::asByteString(const Term& term, const std::string& role, bool isPath) {
    const std::vector<int> numbers = asNumberList(term);
    std::string bytes;
    bytes.reserve(numbers.size());
    for (const int number : numbers) {
        if (number < 0 || number > 255) {
            throw std::runtime_error(role + " contains " + std::to_string(number) +
                                     ", which is outside the supported byte range 0..255.");
        }
        if (isPath && number == 0) {
            throw std::runtime_error(role + " cannot contain a NUL character.");
        }
        bytes.push_back(static_cast<char>(static_cast<unsigned char>(number)));
    }
    return bytes;
}

/** Reads a file as a Church list and optionally applies its continuation. */
Term Evaluator::handleReadFile(const Io& io, bool full, bool callByValue) {
    if (!io.argument) {
        throw std::runtime_error(
            "@readFile requires a path represented as a Church list of Church numerals.");
    }

    Term pathValue = normalize(*io.argument);
    const std::string path = asByteString(pathValue, "@readFile path", true);

    std::ifstream file(path, std::ios::binary);
    if (!file)
        throw std::runtime_error("@readFile could not open '" + path + "'.");
    const std::string contents((std::istreambuf_iterator<char>(file)),
                               std::istreambuf_iterator<char>());
    if (file.bad())
        throw std::runtime_error("@readFile encountered an error while reading '" + path + "'.");

    std::vector<int> bytes;
    bytes.reserve(contents.size());
    for (const unsigned char byte : contents)
        bytes.push_back(byte);
    Term list = makeChurchList(bytes);

    if (!io.continuation)
        return evalImpl(list, full, callByValue);
    return evalImpl(makeApplication(*io.continuation, std::move(list)), full, callByValue);
}

/** Writes a Church list to a file and optionally applies its continuation. */
Term Evaluator::handleWriteFile(const Io& io, bool full, bool callByValue) {
    if (!io.argument || !io.continuation) {
        throw std::runtime_error("@writeFile requires a path and a Church list of Church numerals, "
                                 "with an optional third continuation.");
    }

    Term pathValue = normalize(*io.argument);
    const std::string path = asByteString(pathValue, "@writeFile path", true);

    Term list = normalize(*io.continuation);
    const std::string contents = asByteString(list, "@writeFile values", false);

    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file)
        throw std::runtime_error("@writeFile could not open '" + path + "' for writing.");
    if (!contents.empty())
        file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
    file.close();
    if (!file)
        throw std::runtime_error("@writeFile failed while writing '" + path + "'.");

    if (!io.thirdArgument)
        return evalImpl(list, full, callByValue);
    return evalImpl(makeApplication(*io.thirdArgument, list), full, callByValue);
}

/** Reads a file into a Church list using the call-by-need evaluator. */
std::shared_ptr<Evaluator::NeedValue>
Evaluator::handleReadFile(const Io& io, const NeedEnvironment& env, int level) {
    if (!io.argument) {
        throw std::runtime_error(
            "@readFile requires a path represented as a Church list of Church numerals.");
    }

    const Term pathValue = quoteNeed(evalNeed(*io.argument, env, level), level);
    const std::string path = asByteString(pathValue, "@readFile path", true);

    std::ifstream file(path, std::ios::binary);
    if (!file)
        throw std::runtime_error("@readFile could not open '" + path + "'.");
    const std::string contents((std::istreambuf_iterator<char>(file)),
                               std::istreambuf_iterator<char>());
    if (file.bad())
        throw std::runtime_error("@readFile encountered an error while reading '" + path + "'.");

    std::vector<int> bytes;
    bytes.reserve(contents.size());
    for (const unsigned char byte : contents)
        bytes.push_back(byte);
    Term list = makeChurchList(bytes);

    return io.continuation
               ? evalNeed(makeApplication(*io.continuation, std::move(list)), env, level)
               : evalNeed(list, {}, 0);
}

/** Writes a Church list using the call-by-need evaluator. */
std::shared_ptr<Evaluator::NeedValue>
Evaluator::handleWriteFile(const Io& io, const NeedEnvironment& env, int level) {
    if (!io.argument || !io.continuation) {
        throw std::runtime_error("@writeFile requires a path and a Church list of Church numerals, "
                                 "with an optional third continuation.");
    }

    const Term pathValue = quoteNeed(evalNeed(*io.argument, env, level), level);
    const std::string path = asByteString(pathValue, "@writeFile path", true);

    const Term list = quoteNeed(evalNeed(*io.continuation, env, level), level);
    const std::string contents = asByteString(list, "@writeFile values", false);

    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file)
        throw std::runtime_error("@writeFile could not open '" + path + "' for writing.");
    if (!contents.empty())
        file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
    file.close();
    if (!file)
        throw std::runtime_error("@writeFile failed while writing '" + path + "'.");

    return io.thirdArgument ? evalNeed(makeApplication(*io.thirdArgument, list), env, level)
                            : evalNeed(list, {}, 0);
}

/** Prints a normalized term using the call-by-need evaluator. */
std::shared_ptr<Evaluator::NeedValue>
Evaluator::handleWriteTerm(const Io& io, const NeedEnvironment& env, int level) {
    if (!io.argument)
        throw std::runtime_error("writeTerm requires one term argument.");
    const auto value = evalNeed(*io.argument, env, level);
    const Term normal = quoteNeed(value, level);
    std::cout << termToString(normal);
    return io.continuation ? evalNeed(makeApplication(*io.continuation, normal), env, level)
                           : value;
}

/** Looks up and prints a macro using the call-by-need evaluator. */
std::shared_ptr<Evaluator::NeedValue>
Evaluator::handleWriteMacro(const Io& io, const NeedEnvironment& env, int level) {
    if (!io.argument)
        throw std::runtime_error("writeMacro requires one term argument.");
    const auto value = evalNeed(*io.argument, env, level);
    const Term normal = quoteNeed(value, level);
    for (const auto& [name, macro] : environment) {
        if (normal == macro) {
            std::cout << name;
            return io.continuation ? evalNeed(makeApplication(*io.continuation, normal), env, level)
                                   : value;
        }
    }
    throw std::runtime_error("writeMacro could not find a macro whose definition is "
                             "alpha-equivalent to the supplied term.");
}

/** Prints a Church numeral as an integer using the call-by-need evaluator. */
std::shared_ptr<Evaluator::NeedValue>
Evaluator::handleWriteInt(const Io& io, const NeedEnvironment& env, int level) {
    if (!io.argument)
        throw std::runtime_error("writeInt requires one argument.");
    const auto value = evalNeed(*io.argument, env, level);
    const Term normal = quoteNeed(value, level);
    const auto number = asNumber(normal);
    if (!number) {
        throw std::runtime_error(
            "writeInt expected a Church numeral, but the supplied term does not encode a number.");
    }
    std::cout << *number;
    return io.continuation ? evalNeed(makeApplication(*io.continuation, normal), env, level)
                           : value;
}

/** Prints a Church numeral as a character using the call-by-need evaluator. */
std::shared_ptr<Evaluator::NeedValue>
Evaluator::handleWriteChar(const Io& io, const NeedEnvironment& env, int level) {
    if (!io.argument)
        throw std::runtime_error("writeChar requires one argument.");
    const auto value = evalNeed(*io.argument, env, level);
    const Term normal = quoteNeed(value, level);
    const auto number = asNumber(normal);
    if (!number) {
        throw std::runtime_error(
            "writeChar expected a Church numeral, but the supplied term does not encode a number.");
    }
    std::cout << static_cast<char>(*number);
    return io.continuation ? evalNeed(makeApplication(*io.continuation, normal), env, level)
                           : value;
}

/** Reads one character using the call-by-need evaluator. */
std::shared_ptr<Evaluator::NeedValue>
Evaluator::handleReadChar(const Io& io, const NeedEnvironment& env, int level) {
    if (io.argument && io.continuation) {
        throw std::runtime_error("readChar accepts either one continuation or no arguments.");
    }
    char character;
    if (!(input >> character)) {
        throw std::runtime_error(
            "readChar could not read a character because no input is available.");
    }
    input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    const Term value = makeNumber(static_cast<int>(character));
    const std::shared_ptr<Term> continuation = io.argument ? io.argument : io.continuation;
    return continuation ? evalNeed(makeApplication(*continuation, value), env, level)
                        : evalNeed(value, env, level);
}

/** Reads one integer using the call-by-need evaluator. */
std::shared_ptr<Evaluator::NeedValue>
Evaluator::handleReadInt(const Io& io, const NeedEnvironment& env, int level) {
    if (io.argument && io.continuation) {
        throw std::runtime_error("readInt accepts either one continuation or no arguments.");
    }
    std::string inputText;
    if (!(input >> inputText)) {
        throw std::runtime_error(
            "readInt could not read an integer because no input is available.");
    }
    input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');

    Term value;
    try {
        value = makeNumber(std::stoi(inputText));
    } catch (const std::invalid_argument&) {
        throw std::runtime_error(
            "readInt expected an integer, but the provided input contains invalid characters.");
    } catch (const std::out_of_range&) {
        throw std::runtime_error("readInt received an integer outside the supported range.");
    }

    const std::shared_ptr<Term> continuation = io.argument ? io.argument : io.continuation;
    return continuation ? evalNeed(makeApplication(*continuation, value), env, level)
                        : evalNeed(value, env, level);
}

/** Prints a normalized term and optionally passes it to a continuation. */
Term Evaluator::handleWriteTerm(const Io& io, bool full, bool callByValue) {
    if (!io.argument)
        throw std::runtime_error("writeTerm requires an argument");
    Term argument = normalize(*io.argument);
    std::cout << termToString(argument);

    if (!io.continuation)
        return evalImpl(argument, full, callByValue);
    return evalImpl(makeApplication(*io.continuation, argument), full, callByValue);
}

/** Looks up and prints a macro, then optionally applies a continuation. */
Term Evaluator::handleWriteMacro(const Io& io, bool full, bool callByValue) {
    if (!io.argument)
        throw std::runtime_error("writeMacro requires an argument");

    Term argument = normalize(*io.argument);

    for (const auto& [name, term] : environment) {
        if (argument == term) {
            std::cout << name;

            if (!io.continuation)
                return argument;
            return evalImpl(makeApplication(*io.continuation, argument), full, callByValue);
        }
    }

    throw std::runtime_error("writeMacro: no matching macro");
}

/** Prints a Church numeral as an integer and optionally applies a continuation. */
Term Evaluator::handleWriteInt(const Io& io, bool full, bool callByValue) {
    if (!io.argument)
        throw std::runtime_error("writeInt requires an argument");

    Term argument = normalize(*io.argument);

    if (auto ioNumber = asNumber(argument)) {
        std::cout << *ioNumber;

        if (!io.continuation)
            return argument;
        return evalImpl(makeApplication(*io.continuation, argument), full, callByValue);
    }
    throw std::runtime_error("writeInt: the argument is not a Church numeral");
}

/** Prints a Church numeral as a character and optionally applies a continuation. */
Term Evaluator::handleWriteChar(const Io& io, bool full, bool callByValue) {
    if (!io.argument)
        throw std::runtime_error("writeChar requires an argument");
    Term argument = normalize(*io.argument);
    if (auto ioNumber = asNumber(argument)) {
        char ioCharacter = static_cast<char>(*ioNumber);
        std::cout << ioCharacter;

        if (!io.continuation)
            return argument;
        return evalImpl(makeApplication(*io.continuation, argument), full, callByValue);
    }
    throw std::runtime_error("writeChar: the argument is not a Church numeral");
}

/** Reads one character and optionally applies its Church numeral to a continuation. */
Term Evaluator::handleReadChar(const Io& io, bool full, bool callByValue) {
    if (io.argument && io.continuation) {
        throw std::runtime_error("readChar accepts either one continuation or no arguments.");
    }

    char c;
    if (!(input >> c))
        throw std::runtime_error("readChar: no input available");
    input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    const Term ioCharacter = makeNumber(static_cast<int>(c));

    const std::shared_ptr<Term> continuation = io.argument ? io.argument : io.continuation;
    if (!continuation)
        return ioCharacter;
    return evalImpl(makeApplication(*continuation, ioCharacter), full, callByValue);
}

/** Reads one integer and optionally applies its Church numeral to a continuation. */
Term Evaluator::handleReadInt(const Io& io, bool full, bool callByValue) {
    if (io.argument && io.continuation) {
        throw std::runtime_error("readInt accepts either one continuation or no arguments.");
    }

    std::string inputString;
    if (!(input >> inputString))
        throw std::runtime_error("readInt: no input available");
    input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    try {
        const Term ioNumber = makeNumber(std::stoi(inputString));
        const std::shared_ptr<Term> continuation = io.argument ? io.argument : io.continuation;
        if (!continuation)
            return ioNumber;
        return evalImpl(makeApplication(*continuation, ioNumber), full, callByValue);
    } catch (const std::invalid_argument&) {
        throw std::runtime_error("readInt: invalid integer input");
    } catch (const std::out_of_range&) {
        throw std::runtime_error("readInt: integer out of range");
    }
}