#include "../include/AST.h"
#include "../include/Lexer.h"
#include "../include/Parser.h"

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

/** Counts failed parser assertions in this test executable. */
int failures = 0;

/** Reports the outcome of one parser assertion. */
void check(bool condition, const std::string& name, const std::string& detail = {}) {
    if (condition) {
        std::cout << "PASS [" << name << "]\n";
        return;
    }
    ++failures;
    std::cerr << "FAIL [" << name << "]";
    if (!detail.empty())
        std::cerr << ": " << detail;
    std::cerr << '\n';
}

/** Parses a complete source program for use in parser assertions. */
Program parse(const std::string& source) {
    return Parser(lexer::tokenize(source)).parseProgram();
}

/** Verifies that a term has the expected two-binder Church numeral shape. */
bool isChurchNumeral(const Term& term, int expected) {
    const auto* outer = std::get_if<Lambda>(&term.value);
    if (!outer || !outer->body)
        return false;
    const auto* inner = std::get_if<Lambda>(&outer->body->value);
    if (!inner || !inner->body)
        return false;

    const Term* current = inner->body.get();
    for (int i = 0; i < expected; ++i) {
        const auto* application = std::get_if<Application>(&current->value);
        if (!application || !application->function || !application->argument)
            return false;
        const auto* function = std::get_if<BoundVar>(&application->function->value);
        if (!function || function->index != 1)
            return false;
        current = application->argument.get();
    }
    const auto* zero = std::get_if<BoundVar>(&current->value);
    return zero && zero->index == 0;
}

/** Returns whether parsing throws an error containing every requested fragment. */
bool throwsWith(const std::string& source, const std::vector<std::string>& fragments) {
    try {
        parse(source);
    } catch (const std::exception& error) {
        const std::string message = error.what();
        for (const std::string& fragment : fragments) {
            if (message.find(fragment) == std::string::npos)
                return false;
        }
        return true;
    }
    return false;
}

} // namespace

/** Exercises parsing, binding, numerals, IO forms, and syntax diagnostics. */
int main() {
    std::cout << "\n=== Términos y precedencia ===\n";
    check(termToString(parse("main = x;").definitions[0].term) == "x", "variable libre");
    check(termToString(parse("main = $identity;").definitions[0].term) == "$identity",
          "referencia a macro");
    check(termToString(parse("main = (x);").definitions[0].term) == "x", "paréntesis redundantes");
    check(termToString(parse("main = f x;").definitions[0].term) == "(f x)", "aplicación");
    check(termToString(parse("main = f x y;").definitions[0].term) == "((f x) y)",
          "aplicación asociativa por la izquierda");
    check(termToString(parse("main = f (x y);").definitions[0].term) == "(f (x y))",
          "aplicación parentizada");
    check(termToString(parse("main = Lx.Ly.x;").definitions[0].term) == "Lx.Ly.x",
          "índices de De Bruijn en lambdas anidadas");

    std::cout << "\n=== Numerales Church ===\n";
    const Program numericProgram = parse("zero = 0; one = 1; two = 2; main = 42;");
    check(numericProgram.definitions.size() == 4, "definiciones numéricas");
    check(isChurchNumeral(numericProgram.definitions[0].term, 0),
          "0 se convierte a numeral Church");
    check(isChurchNumeral(numericProgram.definitions[1].term, 1),
          "1 se convierte a numeral Church");
    check(isChurchNumeral(numericProgram.definitions[2].term, 2),
          "2 se convierte a numeral Church");
    check(isChurchNumeral(numericProgram.definitions[3].term, 42),
          "numeral Church de varios dígitos");

    std::cout << "\n=== Definiciones y ubicaciones ===\n";
    const Program definitions = parse("$identity = Lx.x;\nmain = $identity;");
    check(definitions.definitions.size() == 2, "macro y definición ejecutable");
    check(definitions.definitions[0].isMacro && definitions.definitions[0].name == "identity",
          "metadatos de macro");
    check(!definitions.definitions[1].isMacro && definitions.definitions[1].name == "main",
          "metadatos de definición ejecutable");
    check(definitions.definitions[1].location.line == 2 &&
              definitions.definitions[1].location.column == 1 &&
              definitions.definitions[1].location.definitionName == "main",
          "ubicación de definición");
    check(termToString(parse("main = Lfoo.foo;").definitions[0].term) == "Lx.x",
          "parámetro ligado");

    std::cout << "\n=== Operaciones IO ===\n";
    const Program ioProgram = parse("main = @readFile(\"ab\", Lbytes.bytes);"
                                    "write = @writeFile(\"out.bin\", values, Lwritten.written);"
                                    "input = @readChar();");
    const auto& read = std::get<Io>(ioProgram.definitions[0].term.value);
    const auto& write = std::get<Io>(ioProgram.definitions[1].term.value);
    const auto& input = std::get<Io>(ioProgram.definitions[2].term.value);
    check(read.function == "readFile" && read.argument && read.continuation && !read.thirdArgument,
          "readFile con continuación");
    check(*read.argument == makeChurchList({static_cast<int>('a'), static_cast<int>('b')}),
          "ruta string convertida a lista de bytes");
    check(write.function == "writeFile" && write.argument && write.continuation &&
              write.thirdArgument,
          "writeFile conserva sus tres argumentos");
    check(input.function == "readChar" && !input.argument && !input.continuation,
          "IO sin argumentos");

    std::cout << "\n=== Errores de sintaxis contextualizados ===\n";
    check(throwsWith("main = ;", {"Syntax error:", "at definition main", "expected an expression"}),
          "error informa definición y explicación");
    check(throwsWith("\nmain = f (x;", {"at definition main"}), "error en paréntesis sin cerrar");
    check(throwsWith("main = \"not a path\";",
                     {"at definition main", "only valid as the path argument"}),
          "string fuera del argumento de ruta");
    check(throwsWith("main = @readFile(path, , callback);",
                     {"at definition main", "expected an expression"}),
          "argumento IO vacío");
    check(throwsWith("main = @readFile(path, a, b, c);",
                     {"at definition main", "at most three arguments"}),
          "límite de argumentos IO");
    check(throwsWith("main = $main;", {"at definition main", "refers to itself"}),
          "macro autorreferente rechazada");
    check(throwsWith("main = 999999999999999999999999;",
                     {"at definition main", "outside the supported range"}),
          "literal entero fuera de rango");

    std::cout << "\nFallos: " << failures << '\n';
    return failures == 0 ? 0 : 1;
}
