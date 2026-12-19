#pragma once

#include "AST.h"

#include <iostream>
#include <istream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

/**
 * Evaluates a parsed program, including lambda reduction and IO effects.
 */
class Evaluator {
  private:
    Program program; ///< The program whose macros and entry point are evaluated.
    std::map<std::string, Term> environment; ///< Macro definitions available during evaluation.
    std::istream& input;                     ///< Stream used by input operations.

    struct NeedValue; ///< A closure, neutral value, or bound level in lazy evaluation.
    struct NeedThunk; ///< A suspended argument shared by call-by-need evaluation.

    /** The lazy environment maps bound-variable indices to shared thunks. */
    using NeedEnvironment = std::vector<std::shared_ptr<NeedThunk>>;

    /**
     * Substitutes a bound variable and adjusts indices when opening a binder.
     */
    Term substituteBoundVariable(const Term& term, int binderIndex, const Term& replacement);

    /** Replaces free occurrences of a named variable in a term. */
    Term substituteFreeVariable(const Term& term, const std::string& variableName,
                                const Term& replacement);

    /** Decodes a normal-form Church numeral, if the term has that shape. */
    std::optional<int> asNumber(const Term& term);

    /** Decodes a list of Church numerals from a normal-form term. */
    std::vector<int> asNumberList(const Term& term);

    /** Converts a Church list of byte values to a string, validating paths as needed. */
    std::string asByteString(const Term& term, const std::string& role, bool isPath);

    /** Evaluates a term using shared lazy arguments and an explicit lexical environment. */
    std::shared_ptr<NeedValue> evalNeed(const Term& term, const NeedEnvironment& environment,
                                        int level);

    /** Forces a thunk once and reuses its cached value. */
    std::shared_ptr<NeedValue> forceNeed(const std::shared_ptr<NeedThunk>& thunk);

    /** Converts a lazy runtime value back into a normal-form AST term. */
    Term quoteNeed(const std::shared_ptr<NeedValue>& value, int depth);

    /** Evaluates according to the requested normalization and evaluation strategy. */
    Term evalImpl(const Term& term, bool full, bool callByValue);

    /** Computes the full normal form of a term. */
    Term normalize(const Term& term);

    /** Evaluates a term without requiring full normalization beneath lambdas. */
    Term eval(const Term& term);

    /** Evaluates a term using the requested call-by-value strategy. */
    Term eval(const Term& term, bool callByValue);

    /** Handles legacy-evaluator output of a normalized term. */
    Term handleWriteTerm(const Io& io, bool full, bool callByValue);

    /** Handles legacy-evaluator lookup and output of a macro. */
    Term handleWriteMacro(const Io& io, bool full, bool callByValue);

    /** Handles legacy-evaluator output of a Church numeral. */
    Term handleWriteInt(const Io& io, bool full, bool callByValue);

    /** Handles legacy-evaluator output of a Church numeral as a character. */
    Term handleWriteChar(const Io& io, bool full, bool callByValue);

    /** Reads bytes and returns them as a Church list in the legacy evaluator. */
    Term handleReadFile(const Io& io, bool full, bool callByValue);

    /** Writes a Church list of bytes in the legacy evaluator. */
    Term handleWriteFile(const Io& io, bool full, bool callByValue);

    /** Reads one character and passes its numeral to an optional continuation. */
    Term handleReadChar(const Io& io, bool full, bool callByValue);

    /** Reads one integer and passes its numeral to an optional continuation. */
    Term handleReadInt(const Io& io, bool full, bool callByValue);

    /** Handles lazy-evaluator output of a normalized term. */
    std::shared_ptr<NeedValue> handleWriteTerm(const Io& io, const NeedEnvironment& environment,
                                               int level);

    /** Handles lazy-evaluator lookup and output of a macro. */
    std::shared_ptr<NeedValue> handleWriteMacro(const Io& io, const NeedEnvironment& environment,
                                                int level);

    /** Handles lazy-evaluator output of a Church numeral. */
    std::shared_ptr<NeedValue> handleWriteInt(const Io& io, const NeedEnvironment& environment,
                                              int level);

    /** Handles lazy-evaluator output of a Church numeral as a character. */
    std::shared_ptr<NeedValue> handleWriteChar(const Io& io, const NeedEnvironment& environment,
                                               int level);

    /** Reads bytes and returns them as a Church list in the lazy evaluator. */
    std::shared_ptr<NeedValue> handleReadFile(const Io& io, const NeedEnvironment& environment,
                                              int level);

    /** Writes a Church list of bytes in the lazy evaluator. */
    std::shared_ptr<NeedValue> handleWriteFile(const Io& io, const NeedEnvironment& environment,
                                               int level);

    /** Reads one character and passes its numeral to an optional continuation. */
    std::shared_ptr<NeedValue> handleReadChar(const Io& io, const NeedEnvironment& environment,
                                              int level);

    /** Reads one integer and passes its numeral to an optional continuation. */
    std::shared_ptr<NeedValue> handleReadInt(const Io& io, const NeedEnvironment& environment,
                                             int level);

  public:
    /**
     * Creates an evaluator for a program and an optional input stream.
     */
    explicit Evaluator(const Program& program, std::istream& input = std::cin);

    /** Evaluates the program's single non-macro entry definition. */
    Term run();
};
