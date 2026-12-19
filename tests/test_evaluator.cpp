#include "../include/Evaluator.h"
#include "../include/Lexer.h"
#include "../include/Parser.h"

#include <algorithm>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

/** Supplies the predecessor macro used by Church numeral evaluator tests. */
const std::string kPredDefinition = "$pred = Ln.Lf.Lx.n (Lg.Lh.h (g f)) (Lu.x) (Lu.u);\n";

/** Supplies recursive arithmetic and Fibonacci definitions for evaluator tests. */
const std::string kFibonacciDefinitions = "$fix = Lf.(Lx.f (x x))(Lx.f (x x));\n"
                                          "$true = Lx.Ly.x;\n"
                                          "$false = Lx.Ly.y;\n"
                                          "$isZero = Ln.n (Lx.$false) $true;\n"
                                          "$sub = Lm.Ln.n $pred m;\n"
                                          "$add = La.Lb.Lf.Lx.a f (b f x);\n"
                                          "$le1 = Ln.($isZero n) $true ($isZero ($pred n));\n"
                                          "$fib = $fix (Lself. Ln. ($le1 n) n "
                                          "($add (self ($sub n 1)) (self ($sub n 2))));\n";

/** Returns the body of a lambda node, or null when the node is not a lambda. */
const Term* lambdaBody(const Term* term) {
    if (!term || !std::holds_alternative<Lambda>(term->value))
        return nullptr;
    return std::get<Lambda>(term->value).body.get();
}

/** Returns an application node, or null when the term has another node type. */
const Application* application(const Term* term) {
    if (!term || !std::holds_alternative<Application>(term->value))
        return nullptr;
    return &std::get<Application>(term->value);
}

/** Checks whether a term is a bound variable with the requested index. */
bool hasBoundIndex(const Term* term, int index) {
    return term && std::holds_alternative<BoundVar>(term->value) &&
           std::get<BoundVar>(term->value).index == index;
}

/** Verifies the de Bruijn indices generated for the predecessor macro. */
bool parserProducesExpectedPredIndices() {
    const std::string source = kPredDefinition + "main = 0;\n";
    Parser parser(lexer::tokenize(source));
    const Program program = parser.parseProgram();
    const Term* pred = &program.definitions.front().term;

    const Term* nLambda = lambdaBody(pred);
    const Term* fLambda = lambdaBody(nLambda);
    const Term* xLambda = lambdaBody(fLambda);
    const Application* app4 = application(xLambda);
    const Application* app3 = app4 ? application(app4->function.get()) : nullptr;
    const Application* app2 = app3 ? application(app3->function.get()) : nullptr;
    if (!app4 || !app3 || !app2 || !hasBoundIndex(app2->function.get(), 2)) {
        return false;
    }

    const Term* stepG = lambdaBody(app2->argument.get());
    const Term* stepH = lambdaBody(stepG);
    const Application* stepBody = application(stepH);
    const Application* applicationOfGToF =
        stepBody ? application(stepBody->argument.get()) : nullptr;

    return stepBody && hasBoundIndex(stepBody->function.get(), 0) && applicationOfGToF &&
           hasBoundIndex(applicationOfGToF->function.get(), 1) &&
           hasBoundIndex(applicationOfGToF->argument.get(), 3) &&
           hasBoundIndex(lambdaBody(app3->argument.get()), 1) &&
           hasBoundIndex(lambdaBody(app4->argument.get()), 0);
}

/** Evaluates an expression and captures its standard output for assertions. */
std::string evaluate(const std::string& expression, const std::string& ioFunction = "writeTerm",
                     const std::string& definitions = kPredDefinition) {
    const std::string source = definitions + "main = @" + ioFunction + "(" + expression + ");\n";
    Parser parser(lexer::tokenize(source));
    Program program = parser.parseProgram();

    std::ostringstream output;
    std::ostringstream diagnostics;
    std::streambuf* previousOutput = std::cout.rdbuf(output.rdbuf());
    std::streambuf* previousError = std::cerr.rdbuf(diagnostics.rdbuf());
    try {
        Evaluator evaluator(program);
        evaluator.run();
    } catch (...) {
        std::cout.rdbuf(previousOutput);
        std::cerr.rdbuf(previousError);
        throw;
    }
    std::cout.rdbuf(previousOutput);
    std::cerr.rdbuf(previousError);
    return output.str();
}

/** Checks that evaluation prints the expected normal-form term. */
bool expect(const std::string& expression, const std::string& expected) {
    const std::string actual = evaluate(expression);
    if (actual == expected)
        return true;

    std::cerr << expression << ": expected " << expected << ", got " << actual << '\n';
    return false;
}

/** Checks that the requested expression prints the expected integer. */
bool expectWriteInt(const std::string& expression, const std::string& expected) {
    const std::string actual = evaluate(expression, "writeInt");
    if (actual == expected)
        return true;

    std::cerr << "writeInt(" << expression << "): expected " << expected << ", got " << actual
              << '\n';
    return false;
}

/** Verifies that call-by-need evaluates a duplicated argument only once. */
bool needSharesArgumentEvaluation() {
    const std::string output = evaluate("(Ln.Lf.Lx.n f (n f x)) (@writeInt(1))");
    const auto writes = std::count(output.begin(), output.end(), '1');
    if (writes == 1)
        return true;

    std::cerr << "call-by-need should evaluate a duplicated argument once; saw " << writes
              << " writes\n";
    return false;
}

/** Verifies that call-by-need leaves an unused argument unevaluated. */
bool needDoesNotEvaluateUnusedArgument() {
    const std::string output = evaluate("(Lx.Ly.y) (@writeChar(65))");
    if (output.find('A') == std::string::npos)
        return true;

    std::cerr << "call-by-need evaluated an unused argument\n";
    return false;
}

/** Verifies that normalizing a written lambda does not repeat its IO effects. */
bool writingNormalFormDoesNotRepeatItsEffects() {
    const std::string output = evaluate("Lx.@writeChar(65)");
    const auto writes = std::count(output.begin(), output.end(), 'A');
    if (writes == 1)
        return true;

    std::cerr << "normalizing a written lambda should emit its IO once; saw " << writes
              << " writes\n";
    return false;
}

/** Exercises iterative destruction of a deeply nested application term. */
bool destroysDeepTermsWithoutRecursing() {
    Term term = makeBoundVar(0);
    for (int i = 0; i < 5000; ++i) {
        term = makeApplication(makeBoundVar(1), std::move(term));
    }
    return true;
}

/** Checks that the supplied Fibonacci input evaluates to the expected integer. */
bool fibonacciMatches(int input, const std::string& expected) {
    const std::string actual = evaluate("$fib " + std::to_string(input), "writeInt",
                                        kPredDefinition + kFibonacciDefinitions);
    if (actual == expected)
        return true;

    std::cerr << "fib " << input << ": expected " << expected << ", got " << actual << '\n';
    return false;
}

/** Evaluates an expression with a controlled input stream. */
Term evaluateWithInput(const std::string& expression, const std::string& input) {
    const std::string source = "main = " + expression + ";\n";
    Parser parser(lexer::tokenize(source));
    Program program = parser.parseProgram();
    std::istringstream inputStream(input);
    Evaluator evaluator(program, inputStream);
    return evaluator.run();
}

/** Verifies that readChar returns the input byte as a Church numeral. */
bool readCharReturnsChurchNumeral() {
    return evaluateWithInput("@readChar(Lch.ch)", "A\n") == makeNumber(65);
}

/** Verifies that readInt returns the input value as a Church numeral. */
bool readIntReturnsChurchNumeral() {
    return evaluateWithInput("@readInt(Lvalue.value)", "42\n") == makeNumber(42);
}

} // namespace

/** Runs evaluator regressions for substitution, evaluation strategy, and IO. */
int main() {
    if (!parserProducesExpectedPredIndices()) {
        std::cerr << "parser produced incorrect De Bruijn indices for $pred\n";
        return 1;
    }

    if (termToString(makeNumber(0)) != "Lx.Ly.y" || termToString(makeNumber(1)) != "Lx.Ly.(x y)") {
        std::cerr << "makeNumber produced an incorrect Church numeral\n";
        return 1;
    }

    const bool zero = expect("$pred 0", "Lx.Ly.y");
    const bool one = expect("$pred 1", "Lx.Ly.y");
    const bool preservesOuterBinder = expect("Lz.(Lx.Ly.x) z", "Lx.Ly.x");
    const bool removesEliminatedBinder = expect("Lz.(Lx.Ly.z) y", "Lx.Ly.x");
    const bool writeIntegerAcceptsZero = expectWriteInt("$pred 0", "0");
    const bool writeIntegerAcceptsOne = expectWriteInt("$pred 1", "0");
    const bool sharesArgument = needSharesArgumentEvaluation();
    const bool keepsUnusedArgumentLazy = needDoesNotEvaluateUnusedArgument();
    const bool writesNormalFormOnce = writingNormalFormDoesNotRepeatItsEffects();
    const bool destroysDeepTerms = destroysDeepTermsWithoutRecursing();
    const bool fibonacci15 = fibonacciMatches(15, "610");
    const bool fibonacci16 = fibonacciMatches(16, "987");
    const bool fibonacci17 = fibonacciMatches(17, "1597");
    const bool readCharacter = readCharReturnsChurchNumeral();
    const bool readInteger = readIntReturnsChurchNumeral();
    bool writeIntegerRejectsExtraLambda = false;
    try {
        evaluate("Lx.Ly.Lz.z", "writeInt");
    } catch (const std::runtime_error&) {
        writeIntegerRejectsExtraLambda = true;
    }
    if (!writeIntegerRejectsExtraLambda) {
        std::cerr << "writeInt accepted a term with an extra lambda\n";
    }
    return zero && one && preservesOuterBinder && removesEliminatedBinder &&
                   writeIntegerAcceptsZero && writeIntegerAcceptsOne && sharesArgument &&
                   keepsUnusedArgumentLazy && writesNormalFormOnce && destroysDeepTerms &&
                   fibonacci15 && fibonacci16 && fibonacci17 && readCharacter && readInteger &&
                   writeIntegerRejectsExtraLambda
               ? 0
               : 1;
}
