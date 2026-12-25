# Lambda Calculus Interpreter

A C++17 interpreter for a small lambda-calculus language. The program preprocesses
`.lb` source files, tokenizes and parses them into an AST, then evaluates the
result. It supports lazy evaluation, Church-encoded values, and built-in
console I/O.

## Build

From the repository root, build with `g++`:

```powershell
g++ -std=c++17 -O2 -I include src\main.cpp src\Lexer.cpp src\Parser.cpp src\Evaluator.cpp src\io_functions.cpp src\preprocessor.cpp -o lambda.exe
```

## Run

Run the interpreter from the repository root so source and input-file paths
resolve as expected:

```powershell
.\lambda.exe .\lambda-files\countdown.lb
.\lambda.exe .\lambda-files\interpreter\main.lb
```

Programs can read and write console input through the language's built-in I/O
definitions. For example, `@readInt` reads an integer and `@writeInt` prints
one. Some examples also use `input.lambda` as an input file.

## Language

- Lambda abstractions use `Lx.body`; applications are written by juxtaposition
  and associate to the left. Parentheses group expressions.
- The preprocessor handles `$name = expression;` definitions and `insert`
  directives. Shared definitions can be placed in `.lbh` files.
- The interpreter uses Church encodings for numerals, booleans, and lists.

Example:

```text
$identity = Lx.x;
main = identity;
```
<!-- Actividad simulada: 2026-12-25 23:20:38 (commit 1/3) -->
<!-- Actividad simulada: 2026-12-25 23:20:38 (commit 2/3) -->
<!-- Actividad simulada: 2026-12-25 23:20:38 (commit 3/3) -->
