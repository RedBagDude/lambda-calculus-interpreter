#include "../include/Token.h"
#include "../include/Lexer.h"
#include "../include/Parser.h"
#include "../include/AST.h"
#include <iostream>
#include <string>
#include <vector>
#include <variant>

int g_ok = 0, g_fail = 0;

void ok(const std::string& name) {
    ++g_ok;
    std::cout << "OK   [" << name << "]\n";
}

void fail(const std::string& name, const std::string& detail) {
    ++g_fail;
    std::cerr << "FAIL [" << name << "]: " << detail << "\n";
}

// Convierte un Term a string (definida aquí porque AST.h no la tiene)
std::string termToString(const Term& t) {
    return std::visit([](auto&& n) -> std::string {
        using T = std::decay_t<decltype(n)>;

        if constexpr (std::is_same_v<T, Variable>) {
            return n.name;
        }
        else if constexpr (std::is_same_v<T, Number>) {
            return std::to_string(n.value);
        }
        else if constexpr (std::is_same_v<T, Macro>) {
            return "$" + n.name;
        }
        else if constexpr (std::is_same_v<T, Application>) {
            return "(" + termToString(*n.function) + " " + termToString(*n.argument) + ")";
        }
        else if constexpr (std::is_same_v<T, Lambda>) {
            return "L" + n.parameter + "." + termToString(*n.body);
        }
        else { // IO
            std::string out = "@" + n.function + "(";
            if (n.argument) out += termToString(*n.argument);
            return out + ")";
        }
    }, t.value);
}

void expect_parse(const std::string& input,
                  const std::vector<std::string>& expected_terms,
                  const std::string& name) {
    auto tokens = Lexer::tokenize(input);
    Parser p(tokens);

    Program prog;
    try {
        prog = p.parseProgram();
    } catch (const std::exception& e) {
        fail(name + ": excepción", e.what());
        return;
    }

    if (prog.definitions.size() != expected_terms.size()) {
        fail(name + ": tamaño",
             "esperaba " + std::to_string(expected_terms.size())
             + " definiciones, obtuve " + std::to_string(prog.definitions.size()));
        return;
    }

    for (std::size_t i = 0; i < expected_terms.size(); ++i) {
        std::string got = termToString(prog.definitions[i].term);
        if (got != expected_terms[i]) {
            fail(name + ": def " + std::to_string(i),
                 "esperaba '" + expected_terms[i] + "', obtuve '" + got + "'");
            return;
        }
    }
    ok(name);
}

void expect_parse_error(const std::string& input, const std::string& name) {
    auto tokens = Lexer::tokenize(input);
    Parser p(tokens);
    try {
        p.parseProgram();
        fail(name, "esperaba excepción, no lanzó");
    } catch (const std::exception&) {
        ok(name);
    }
}

int main() {
    std::cout << "\n=== Átomos ===\n";
    expect_parse("main = x;",        {"x"},       "variable");
    expect_parse("main = 42;",       {"42"},      "número");
    expect_parse("main = $foo;",     {"$foo"},    "macro");
    expect_parse("main = (x);",      {"x"},       "paréntesis");

    std::cout << "\n=== Aplicación ===\n";
    expect_parse("main = f x;",      {"(f x)"},          "app simple");
    expect_parse("main = f x y;",    {"((f x) y)"},      "app asociativa izquierda");
    expect_parse("main = f (x y);",  {"(f (x y))"},      "app asociativa derecha");
    expect_parse("main = (f x) y;",  {"((f x) y)"},      "paréntesis en app");

    std::cout << "\n=== Lambda ===\n";
    expect_parse("main = Lx.x;",         {"Lx.x"},         "lambda identidad");
    expect_parse("main = Lx.f x;",       {"Lx.(f x)"},     "lambda cuerpo app");
    expect_parse("main = Lx.Ly.x;",      {"Lx.Ly.x"},      "lambda anidada");
    expect_parse("main = Lx.f (g x);",   {"Lx.(f (g x))"}, "lambda con paréntesis");
    expect_parse("main = (Lx.x) y;",     {"(Lx.x y)"},     "lambda aplicada");

    std::cout << "\n=== IO ===\n";
    expect_parse("main = @input();",       {"@input()"},           "IO sin args");
    expect_parse("main = @writeln(42);",   {"@writeln(42)"},        "IO con número");
    expect_parse("main = @writeln(x);",    {"@writeln(x)"},         "IO con variable");
    expect_parse("main = @writeln(Lx.x);", {"@writeln(Lx.x)"},      "IO con lambda");
    expect_parse("main = @writeln(f x);",  {"@writeln((f x))"},     "IO con app");

    std::cout << "\n=== Definiciones ===\n";
    expect_parse("main = 42;",           {"42"},     "definición simple");
    expect_parse("$succ = Ln.n;",        {"Ln.n"},   "definición macro");
    expect_parse("main = 1; $foo = 2;",  {"1", "2"}, "dos definiciones");
    expect_parse("$a = 1; $b = 2; main = 3;", {"1", "2", "3"}, "tres definiciones");

    std::cout << "\n=== Errores ===\n";
    expect_parse_error("main = ;",          "falta término");
    expect_parse_error("main = f (x;",      "paréntesis sin cerrar");
    expect_parse_error("main = @input;",    "IO sin paréntesis");
    expect_parse_error("= x;",              "falta nombre");
    expect_parse_error("main x;",           "falta =");
    expect_parse_error("main = x",          "falta ;");
    expect_parse_error("main = ?;",         "carácter inválido");

    std::cout << "\n=========================\n";
    std::cout << "Pasados: " << g_ok << "\n";
    std::cout << "Fallados: " << g_fail << "\n";
    return g_fail > 0 ? 1 : 0;
}