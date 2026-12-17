#include "../include/AST.h"
#include "../include/Lexer.h"
#include "../include/Parser.h"

#include <iostream>
#include <set>
#include <string>

namespace {

int failures = 0;

void check(bool condition, const std::string& name) {
    if (condition) {
        std::cout << "PASS [" << name << "]\n";
        return;
    }
    ++failures;
    std::cerr << "FAIL [" << name << "]\n";
}

Term parse_term(const std::string& expression) {
    Parser parser(Lexer::tokenize("main = " + expression + ";"));
    return parser.parseProgram().definitions.front().term;
}

}

int main() {
    check(termToString(makeBoundVar(0)) == "?", "bound variable fuera de contexto");
    check(termToString(makeFreeVar("free")) == "free", "representación de variable libre");
    check(termToString(makeMacro("identity")) == "$identity", "representación de macro");
    check(lc(makeLambda(makeBoundVar(0))), "lambda cerrada");
    check(!lc(makeBoundVar(0)), "variable ligada libre rechazada");
    check(lc(makeChurchList({0, 1, 255})), "lista Church cerrada");
    check(termToString(makeChurchList({})) == "Lx.Ly.y", "representación de lista vacía");

    check(parse_term("Lx.x") == parse_term("Ly.y"), "igualdad alfa de lambdas");
    check(!(parse_term("Lx.x") == parse_term("Lx.y")), "lambdas con cuerpos distintos");

    std::set<std::string> free_variables;
    collectFreeVars(parse_term("@writeFile(path, values, callback)"), free_variables);
    check(free_variables == std::set<std::string>{"callback", "path", "values"},
          "recorrido de variables libres en los tres argumentos IO");

    const Term io = makeIO(
        "writeFile",
        std::make_shared<Term>(makeFreeVar("path")),
        std::make_shared<Term>(makeFreeVar("values")),
        std::make_shared<Term>(makeFreeVar("continuation"))
    );
    check(termToString(io) == "@writeFile(path, values, continuation)",
          "impresión de los tres argumentos IO");
    check(io == parse_term("@writeFile(path, values, continuation)"),
          "igualdad de IO con tercer argumento");

    Term malformed = makeBoundVar(0);
    for (int i = 0; i < 5000; ++i) {
        malformed = makeApplication(makeBoundVar(1), std::move(malformed));
    }
    check(true, "destrucción iterativa de términos profundos");

    std::cout << "\nFallos: " << failures << '\n';
    return failures == 0 ? 0 : 1;
}
