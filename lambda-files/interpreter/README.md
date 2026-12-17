# Pure lambda-calculus interpreter

This project is implemented in `.lb` and `.lbh`. It reads one expression from
`input.lambda`, parses it into a Church-encoded AST with de Bruijn indices,
reduces it to normal form using normal-order beta reduction, and prints the
result. The input file contains only lambda terms: no macros, definitions, or
IO operations.

Run from the repository root:

```sh
.\lambda.exe .\lambda-files\interpreter\main.lb
```

The current parser accepts lowercase, single-character variable names,
`Lx.term` abstractions, juxtaposed applications, and parentheses. Inputs should
be closed terms. The printer chooses fresh letters cyclically, so deeply nested
terms beyond 26 active binders are not guaranteed to print capture-free.

Files:

- `core.lbh`: booleans, numerals, lists, and AST constructors
- `parser.lbh`: pure-expression parser and variable resolution
- `reducer.lbh`: shifting, substitution, and normal-order normalization
- `printer.lbh`: normal-form rendering
- `main.lb`: file IO and module composition
- `input.lambda`: replace this with the pure lambda expression to evaluate
