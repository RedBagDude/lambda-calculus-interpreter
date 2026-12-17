# lambda-calculus-interpreter
A lightweight interpreter for my adapted version of lambda calculus,  to be used as a real programming language. Written in C++

## Preprocessor

Source files can include a lambda header with a directive on its own line:

```text
insert "path/to/macros.lbh";
```

The path is resolved relative to the source file. Inserted files must use the
`.lbh` extension and may contain only macro definitions (such as
`$identity = Lx.x;`); regular definitions, including `main`, are rejected.
Headers can insert other `.lbh` files using the same directive; nested paths
are resolved relative to the header containing the directive. Inclusion cycles
are rejected, and each canonical header is expanded only once per source file,
even when multiple headers include it. Header contents are inserted before the
source is tokenized.

Parser and runtime diagnostics identify the definition that failed and report
the 1-based line and column of the offending token or operation. If evaluation
fails inside a macro body, the diagnostic points to that macro definition.

## File IO

`@readFile(path[, continuation])` reads a file and returns its contents as a
Church-encoded list of Church numerals. `@writeFile(path, values[, continuation])`
writes that list and returns it. If a continuation is supplied, the result is
passed to it and the IO expression returns the continuation's result.

The path argument can be either a quoted string (for example,
`@readFile("data.txt")`) or a Church list of numerals. File contents always
use the list representation used by the language's other text values:
`$nil = Lc.Ln.n;` and
`$cons = Lhead.Ltail.Lc.Ln.c head (tail c n);`. Elements are byte values from 0 to
255, so file contents are handled byte-for-byte, including embedded NUL bytes;
paths cannot contain NUL. Quoted paths support `\"`, `\\`, `\n`, `\r`, `\t`,
and `\0` escapes. Relative paths use the process working directory, and
`@writeFile` truncates an existing file.
