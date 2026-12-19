#include "../include/AST.h"
#include "../include/Lexer.h"
#include "../include/Parser.h"

#include <iostream>
#include <set>
#include <string>

namespace {

/** Counts failed checks in this test executable. */
int failures = 0;

/** Reports the outcome of one AST invariant check. */
void check(bool condition, const std::string& name) {
    if (condition) {
        std::cout << "PASS [" << name << "]\n";
        return;
    }
    ++failures;
    std::cerr << "FAIL [" << name << "]\n";
}

/** Parses one expression by wrapping it in a temporary entry definition. */
Term parseTerm(const std::string& expression) {
    Parser parser(lexer::tokenize("main = " + expression + ";"));
    return parser.parseProgram().definitions.front().term;
}

} // namespace

/** Exercises AST construction, printing, scope validation, and equality. */
int main() {
    check(termToString(makeBoundVar(0)) == "?", "bound variable fuera de contexto");
    check(termToString(makeFreeVar("free")) == "free", "representación de variable libre");
    check(termToString(makeMacro("identity")) == "$identity", "representación de macro");
    check(isWellScoped(makeLambda(makeBoundVar(0))), "lambda cerrada");
    check(!isWellScoped(makeBoundVar(0)), "variable ligada libre rechazada");
    check(!isWellScoped(makeBoundVar(-1)), "índice de variable negativo rechazado");
    check(isWellScoped(makeChurchList({0, 1, 255})), "lista Church cerrada");
    check(termToString(makeChurchList({})) == "Lx.Ly.y", "representación de lista vacía");

    check(parseTerm("Lx.x") == parseTerm("Ly.y"), "igualdad alfa de lambdas");
    check(!(parseTerm("Lx.x") == parseTerm("Lx.y")), "lambdas con cuerpos distintos");

    std::set<std::string> freeVariables;
    collectFreeVars(parseTerm("@writeFile(path, values, callback)"), freeVariables);
    check(freeVariables == std::set<std::string>{"callback", "path", "values"},
          "recorrido de variables libres en los tres argumentos IO");

    const Term io = makeIo("writeFile", std::make_shared<Term>(makeFreeVar("path")),
                           std::make_shared<Term>(makeFreeVar("values")),
                           std::make_shared<Term>(makeFreeVar("continuation")));
    check(termToString(io) == "@writeFile(path, values, continuation)",
          "impresión de los tres argumentos IO");
    check(io == parseTerm("@writeFile(path, values, continuation)"),
          "igualdad de IO con tercer argumento");

    Term malformed = makeBoundVar(0);
    for (int i = 0; i < 5000; ++i) {
        malformed = makeApplication(makeBoundVar(1), std::move(malformed));
    }
    check(true, "destrucción iterativa de términos profundos");

    std::cout << "\nFallos: " << failures << '\n';
    return failures == 0 ? 0 : 1;
}
