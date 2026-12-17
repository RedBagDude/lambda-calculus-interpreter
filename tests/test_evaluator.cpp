#include "../include/Evaluator.h"
#include "../include/Lexer.h"
#include "../include/Parser.h"

#include <algorithm>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

const std::string pred_definition =
    "$pred = Ln.Lf.Lx.n (Lg.Lh.h (g f)) (Lu.x) (Lu.u);\n";

const std::string fibonacci_definitions =
    "$fix = Lf.(Lx.f (x x))(Lx.f (x x));\n"
    "$true = Lx.Ly.x;\n"
    "$false = Lx.Ly.y;\n"
    "$isZero = Ln.n (Lx.$false) $true;\n"
    "$sub = Lm.Ln.n $pred m;\n"
    "$add = La.Lb.Lf.Lx.a f (b f x);\n"
    "$le1 = Ln.($isZero n) $true ($isZero ($pred n));\n"
    "$fib = $fix (Lself. Ln. ($le1 n) n "
        "($add (self ($sub n 1)) (self ($sub n 2))));\n";

const Term* lambdaBody(const Term* term) {
    if (!term || !std::holds_alternative<Lambda>(term->value)) return nullptr;
    return std::get<Lambda>(term->value).body.get();
}

const Application* application(const Term* term) {
    if (!term || !std::holds_alternative<Application>(term->value)) return nullptr;
    return &std::get<Application>(term->value);
}

bool hasBoundIndex(const Term* term, int index) {
    return term && std::holds_alternative<BoundVar>(term->value)
        && std::get<BoundVar>(term->value).index == index;
}

bool parserProducesExpectedPredIndices() {
    const std::string source = pred_definition + "main = 0;\n";
    Parser parser(Lexer::tokenize(source));
    const Program program = parser.parseProgram();
    const Term* pred = &program.definitions.front().term;

    const Term* n_lambda = lambdaBody(pred);
    const Term* f_lambda = lambdaBody(n_lambda);
    const Term* x_lambda = lambdaBody(f_lambda);
    const Application* app4 = application(x_lambda);
    const Application* app3 = app4 ? application(app4->function.get()) : nullptr;
    const Application* app2 = app3 ? application(app3->function.get()) : nullptr;
    if (!app4 || !app3 || !app2 || !hasBoundIndex(app2->function.get(), 2)) {
        return false;
    }

    const Term* step_g = lambdaBody(app2->argument.get());
    const Term* step_h = lambdaBody(step_g);
    const Application* step_body = application(step_h);
    const Application* g_f = step_body
        ? application(step_body->argument.get())
        : nullptr;

    return step_body
        && hasBoundIndex(step_body->function.get(), 0)
        && g_f
        && hasBoundIndex(g_f->function.get(), 1)
        && hasBoundIndex(g_f->argument.get(), 3)
        && hasBoundIndex(lambdaBody(app3->argument.get()), 1)
        && hasBoundIndex(lambdaBody(app4->argument.get()), 0);
}

std::string evaluate(const std::string& expression,
                     const std::string& io_function = "writeTerm",
                     const std::string& definitions = pred_definition) {
    const std::string source = definitions
        + "main = @" + io_function + "(" + expression + ");\n";
    Parser parser(Lexer::tokenize(source));
    Program program = parser.parseProgram();

    std::ostringstream output;
    std::ostringstream diagnostics;
    std::streambuf* previous_output = std::cout.rdbuf(output.rdbuf());
    std::streambuf* previous_error = std::cerr.rdbuf(diagnostics.rdbuf());
    try {
        Evaluator evaluator(program);
        evaluator.run();
    } catch (...) {
        std::cout.rdbuf(previous_output);
        std::cerr.rdbuf(previous_error);
        throw;
    }
    std::cout.rdbuf(previous_output);
    std::cerr.rdbuf(previous_error);
    return output.str();
}

bool expect(const std::string& expression, const std::string& expected) {
    const std::string actual = evaluate(expression);
    if (actual == expected) return true;

    std::cerr << expression << ": expected " << expected
              << ", got " << actual << '\n';
    return false;
}

bool expectWriteInt(const std::string& expression, const std::string& expected) {
    const std::string actual = evaluate(expression, "writeInt");
    if (actual == expected) return true;

    std::cerr << "writeInt(" << expression << "): expected " << expected
              << ", got " << actual << '\n';
    return false;
}

bool needSharesArgumentEvaluation() {
    const std::string output =
        evaluate("(Ln.Lf.Lx.n f (n f x)) (@writeInt(1))");
    const auto writes = std::count(output.begin(), output.end(), '1');
    if (writes == 1) return true;

    std::cerr << "call-by-need should evaluate a duplicated argument once; saw "
              << writes << " writes\n";
    return false;
}

bool needDoesNotEvaluateUnusedArgument() {
    const std::string output = evaluate("(Lx.Ly.y) (@writeChar(65))");
    if (output.find('A') == std::string::npos) return true;

    std::cerr << "call-by-need evaluated an unused argument\n";
    return false;
}

bool writingNormalFormDoesNotRepeatItsEffects() {
    const std::string output = evaluate("Lx.@writeChar(65)");
    const auto writes = std::count(output.begin(), output.end(), 'A');
    if (writes == 1) return true;

    std::cerr << "normalizing a written lambda should emit its IO once; saw "
              << writes << " writes\n";
    return false;
}

bool destroysDeepTermsWithoutRecursing() {
    Term term = makeBoundVar(0);
    for (int i = 0; i < 5000; ++i) {
        term = makeApplication(makeBoundVar(1), std::move(term));
    }
    return true;
}

bool fibonacciMatches(int input, const std::string& expected) {
    const std::string actual = evaluate(
        "$fib " + std::to_string(input), "writeInt",
        pred_definition + fibonacci_definitions
    );
    if (actual == expected) return true;

    std::cerr << "fib " << input << ": expected " << expected
              << ", got " << actual << '\n';
    return false;
}

Term evaluateWithInput(const std::string& expression, const std::string& input) {
    const std::string source = "main = " + expression + ";\n";
    Parser parser(Lexer::tokenize(source));
    Program program = parser.parseProgram();
    std::istringstream input_stream(input);
    Evaluator evaluator(program, input_stream);
    return evaluator.run();
}

bool readCharReturnsChurchNumeral() {
    return evaluateWithInput("@readChar(Lch.ch)", "A\n") == makeNumber(65);
}

bool readIntReturnsChurchNumeral() {
    return evaluateWithInput("@readInt(Lvalue.value)", "42\n") == makeNumber(42);
}

}

int main() {
    if (!parserProducesExpectedPredIndices()) {
        std::cerr << "parser produced incorrect De Bruijn indices for $pred\n";
        return 1;
    }

    if (termToString(makeNumber(0)) != "Lx.Ly.y"
        || termToString(makeNumber(1)) != "Lx.Ly.(x y)") {
        std::cerr << "makeNumber produced an incorrect Church numeral\n";
        return 1;
    }

    const bool zero = expect("$pred 0", "Lx.Ly.y");
    const bool one = expect("$pred 1", "Lx.Ly.y");
    const bool preserves_outer_binder =
        expect("Lz.(Lx.Ly.x) z", "Lx.Ly.x");
    const bool removes_eliminated_binder =
        expect("Lz.(Lx.Ly.z) y", "Lx.Ly.x");
    const bool write_int_accepts_zero = expectWriteInt("$pred 0", "0");
    const bool write_int_accepts_one = expectWriteInt("$pred 1", "0");
    const bool shares_argument = needSharesArgumentEvaluation();
    const bool keeps_unused_argument_lazy = needDoesNotEvaluateUnusedArgument();
    const bool writes_normal_form_once = writingNormalFormDoesNotRepeatItsEffects();
    const bool destroys_deep_terms = destroysDeepTermsWithoutRecursing();
    const bool fibonacci15 = fibonacciMatches(15, "610");
    const bool fibonacci16 = fibonacciMatches(16, "987");
    const bool fibonacci17 = fibonacciMatches(17, "1597");
    const bool read_char = readCharReturnsChurchNumeral();
    const bool read_int = readIntReturnsChurchNumeral();
    bool write_int_rejects_extra_lambda = false;
    try {
        evaluate("Lx.Ly.Lz.z", "writeInt");
    } catch (const std::runtime_error&) {
        write_int_rejects_extra_lambda = true;
    }
    if (!write_int_rejects_extra_lambda) {
        std::cerr << "writeInt accepted a term with an extra lambda\n";
    }
    return zero && one && preserves_outer_binder
        && removes_eliminated_binder && write_int_accepts_zero
        && write_int_accepts_one && shares_argument && keeps_unused_argument_lazy
        && writes_normal_form_once && destroys_deep_terms
        && fibonacci15 && fibonacci16 && fibonacci17
        && read_char && read_int
        && write_int_rejects_extra_lambda
        ? 0
        : 1;
}
