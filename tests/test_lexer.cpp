#include "../include/Lexer.h"
#include "../include/Token.h"
#include <iostream>
#include <string>
#include <vector>

/** Counts successful lexer assertions. */
int passCount = 0;

/** Counts failed lexer assertions. */
int failureCount = 0;

/** Records one successful assertion by name. */
void ok(const std::string& name) {
    ++passCount;
    std::cout << "OK   [" << name << "]\n";
}

/** Records one failed assertion with an explanatory message. */
void fail(const std::string& name, const std::string& detail) {
    ++failureCount;
    std::cerr << "FAIL [" << name << "]: " << detail << "\n";
}

/** Checks a token's type and decoded value. */
void expectToken(const Token& token, TokenType type, const std::string& value,
                 const std::string& name) {
    if (token.type != type) {
        fail(name, "esperaba tipo " + std::to_string((int)type) + ", obtuve " +
                       std::to_string((int)token.type));
        return;
    }
    if (token.value != value) {
        fail(name, "esperaba value '" + value + "', obtuve '" + token.value + "'");
        return;
    }
    ok(name);
}

/** Checks that tokenizing input produces the expected token sequence. */
void expectTokens(const std::string& input,
                  const std::vector<std::pair<TokenType, std::string>>& expected,
                  const std::string& name) {
    const auto tokens = lexer::tokenize(input);
    if (tokens.size() != expected.size()) {
        fail(name + ": tamaño", "esperaba " + std::to_string(expected.size()) + " tokens, obtuve " +
                                    std::to_string(tokens.size()));
        return;
    }

    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (tokens[i].type != expected[i].first) {
            fail(name + ": token " + std::to_string(i),
                 "esperaba tipo " + std::to_string((int)expected[i].first) + ", obtuve " +
                     std::to_string((int)tokens[i].type));
            return;
        }
        if (tokens[i].value != expected[i].second) {
            fail(name + ": token " + std::to_string(i),
                 "esperaba value '" + expected[i].second + "', obtuve '" + tokens[i].value + "'");
            return;
        }
    }
    ok(name);
}

/** Checks the 1-based position assigned to a token. */
void expectLocation(const std::string& input, std::size_t tokenIndex, std::size_t line,
                    std::size_t column, const std::string& name) {
    const auto tokens = lexer::tokenize(input);
    if (tokenIndex >= tokens.size()) {
        fail(name, "no existe el token solicitado");
        return;
    }
    if (tokens[tokenIndex].line != line || tokens[tokenIndex].column != column) {
        fail(name, "esperaba línea " + std::to_string(line) + ", columna " +
                       std::to_string(column) + "; obtuve línea " +
                       std::to_string(tokens[tokenIndex].line) + ", columna " +
                       std::to_string(tokens[tokenIndex].column));
        return;
    }
    ok(name);
}

/** Checks the first token produced for input. */
void expectFirstToken(const std::string& input, TokenType type, const std::string& value,
                      const std::string& name) {
    const auto tokens = lexer::tokenize(input);
    if (tokens.empty() || tokens.front().type != type || tokens.front().value != value) {
        fail(name, "el primer token no coincide con lo esperado");
        return;
    }
    ok(name);
}

/** Runs the lexer checks for syntax, comments, strings, and source positions. */
int main() {
    std::cout << "\n=== Identificadores ===\n";
    expectTokens("x", {{TokenType::Identifier, "x"}, {TokenType::EndOfFile, ""}},
                 "identificador simple");
    expectTokens("abc", {{TokenType::Identifier, "abc"}, {TokenType::EndOfFile, ""}},
                 "identificador de 3 letras");
    expectTokens("x1", {{TokenType::Identifier, "x1"}, {TokenType::EndOfFile, ""}},
                 "identificador con dígito");
    expectTokens("x_y", {{TokenType::Identifier, "x_y"}, {TokenType::EndOfFile, ""}},
                 "identificador con underscore");
    expectTokens("a1_b2_c3", {{TokenType::Identifier, "a1_b2_c3"}, {TokenType::EndOfFile, ""}},
                 "identificador mixto");
    expectTokens(
        "x y",
        {{TokenType::Identifier, "x"}, {TokenType::Identifier, "y"}, {TokenType::EndOfFile, ""}},
        "dos identificadores");

    std::cout << "\n=== Números ===\n";
    expectTokens("0", {{TokenType::Number, "0"}, {TokenType::EndOfFile, ""}}, "número 0");
    expectTokens("42", {{TokenType::Number, "42"}, {TokenType::EndOfFile, ""}}, "número 42");
    expectTokens("1234567890", {{TokenType::Number, "1234567890"}, {TokenType::EndOfFile, ""}},
                 "número largo");
    expectTokens("42 7",
                 {{TokenType::Number, "42"}, {TokenType::Number, "7"}, {TokenType::EndOfFile, ""}},
                 "dos números");

    std::cout << "\n=== Lambda ===\n";
    expectTokens("L", {{TokenType::Lambda, ""}, {TokenType::EndOfFile, ""}}, "lambda sola");
    expectTokens("Lx.x",
                 {{TokenType::Lambda, ""},
                  {TokenType::Identifier, "x"},
                  {TokenType::Dot, ""},
                  {TokenType::Identifier, "x"},
                  {TokenType::EndOfFile, ""}},
                 "lambda Lx.x");
    expectTokens("Lfoo.bar",
                 {{TokenType::Lambda, ""},
                  {TokenType::Identifier, "foo"},
                  {TokenType::Dot, ""},
                  {TokenType::Identifier, "bar"},
                  {TokenType::EndOfFile, ""}},
                 "lambda Lfoo.bar");

    std::cout << "\n=== Macros ===\n";
    expectTokens("$foo", {{TokenType::Macro, "foo"}, {TokenType::EndOfFile, ""}}, "macro válida");
    expectTokens("$a1_b2", {{TokenType::Macro, "a1_b2"}, {TokenType::EndOfFile, ""}},
                 "macro con dígitos y _");
    expectTokens("$foo $bar",
                 {{TokenType::Macro, "foo"}, {TokenType::Macro, "bar"}, {TokenType::EndOfFile, ""}},
                 "dos macros");
    expectTokens("$1foo", {{TokenType::Unknown, "$1foo"}, {TokenType::EndOfFile, ""}},
                 "macro inválida empieza por dígito");
    expectTokens("$_foo", {{TokenType::Unknown, "$_foo"}, {TokenType::EndOfFile, ""}},
                 "macro inválida empieza por _");
    expectTokens("$", {{TokenType::Unknown, "$"}, {TokenType::EndOfFile, ""}}, "macro vacía");

    std::cout << "\n=== IO ===\n";
    expectTokens("@input", {{TokenType::Io, "input"}, {TokenType::EndOfFile, ""}}, "IO válida");
    expectTokens("@writeln", {{TokenType::Io, "writeln"}, {TokenType::EndOfFile, ""}},
                 "IO writeln");
    expectTokens("@a1_b2", {{TokenType::Io, "a1_b2"}, {TokenType::EndOfFile, ""}},
                 "IO con dígitos y _");
    expectTokens("@1foo", {{TokenType::Unknown, "@1foo"}, {TokenType::EndOfFile, ""}},
                 "IO inválida empieza por dígito");
    expectTokens("@_foo", {{TokenType::Unknown, "@_foo"}, {TokenType::EndOfFile, ""}},
                 "IO inválida empieza por _");
    expectTokens("@", {{TokenType::Unknown, "@"}, {TokenType::EndOfFile, ""}}, "IO vacía");
    expectTokens("@readFile(\"file.txt\")",
                 {{TokenType::Io, "readFile"},
                  {TokenType::LeftParen, ""},
                  {TokenType::String, "file.txt"},
                  {TokenType::RightParen, ""},
                  {TokenType::EndOfFile, ""}},
                 "ruta string para IO");
    expectTokens("@readFile(path, continuation)",
                 {{TokenType::Io, "readFile"},
                  {TokenType::LeftParen, ""},
                  {TokenType::Identifier, "path"},
                  {TokenType::Comma, ""},
                  {TokenType::Identifier, "continuation"},
                  {TokenType::RightParen, ""},
                  {TokenType::EndOfFile, ""}},
                 "coma entre argumentos IO");

    std::cout << "\n=== Símbolos ===\n";
    expectTokens("(", {{TokenType::LeftParen, ""}, {TokenType::EndOfFile, ""}}, "LPAREN");
    expectTokens(")", {{TokenType::RightParen, ""}, {TokenType::EndOfFile, ""}}, "RPAREN");
    expectTokens(".", {{TokenType::Dot, ""}, {TokenType::EndOfFile, ""}}, "DOT");
    expectTokens("=", {{TokenType::Assign, ""}, {TokenType::EndOfFile, ""}}, "ASSIGN");
    expectTokens(";", {{TokenType::Semicolon, ""}, {TokenType::EndOfFile, ""}}, "SEMICOLON");
    expectTokens(",", {{TokenType::Comma, ""}, {TokenType::EndOfFile, ""}}, "COMMA");
    expectTokens(
        "()", {{TokenType::LeftParen, ""}, {TokenType::RightParen, ""}, {TokenType::EndOfFile, ""}},
        "paréntesis");
    expectTokens("x = 42;",
                 {{TokenType::Identifier, "x"},
                  {TokenType::Assign, ""},
                  {TokenType::Number, "42"},
                  {TokenType::Semicolon, ""},
                  {TokenType::EndOfFile, ""}},
                 "asignación");

    std::cout << "\n=== Comentarios ===\n";
    expectTokens("-- comentario", {{TokenType::EndOfFile, ""}}, "comentario de línea");
    expectTokens("-- comentario\nx", {{TokenType::Identifier, "x"}, {TokenType::EndOfFile, ""}},
                 "comentario de línea y token");
    expectTokens("/* comentario */", {{TokenType::EndOfFile, ""}}, "comentario de bloque");
    expectTokens("/* bloque\nmultilínea */ x",
                 {{TokenType::Identifier, "x"}, {TokenType::EndOfFile, ""}},
                 "comentario de bloque multilínea");
    expectTokens(
        "x /* comentario */ y",
        {{TokenType::Identifier, "x"}, {TokenType::Identifier, "y"}, {TokenType::EndOfFile, ""}},
        "comentario entre tokens");

    std::cout << "\n=== Strings ===\n";
    expectTokens(R"("plain text")", {{TokenType::String, "plain text"}, {TokenType::EndOfFile, ""}},
                 "string sin escapes");
    expectTokens(R"("quote: \" slash: \\ line:\n tab:\t nul:\0")",
                 {{TokenType::String, std::string("quote: \" slash: \\ line:\n tab:\t nul:\0", 36)},
                  {TokenType::EndOfFile, ""}},
                 "escapes de string");
    expectFirstToken(R"("bad\q")", TokenType::Unknown, "invalid string escape sequence '\\q'.",
                     "escape desconocido rechazado");
    expectTokens("\"unterminated",
                 {{TokenType::Unknown, "unterminated string literal"}, {TokenType::EndOfFile, ""}},
                 "string sin cerrar");

    std::cout << "\n=== Whitespace ===\n";
    expectTokens("", {{TokenType::EndOfFile, ""}}, "vacío");
    expectTokens("   ", {{TokenType::EndOfFile, ""}}, "solo espacios");
    expectTokens("\t\t", {{TokenType::EndOfFile, ""}}, "solo tabs");
    expectTokens("  x  ", {{TokenType::Identifier, "x"}, {TokenType::EndOfFile, ""}},
                 "x con espacios");
    expectTokens(
        "x\ty",
        {{TokenType::Identifier, "x"}, {TokenType::Identifier, "y"}, {TokenType::EndOfFile, ""}},
        "x tab y");

    std::cout << "\n=== Caracteres desconocidos ===\n";
    expectTokens("?", {{TokenType::Unknown, "?"}, {TokenType::EndOfFile, ""}}, "UNKNOWN ?");
    expectTokens("#", {{TokenType::Unknown, "#"}, {TokenType::EndOfFile, ""}}, "UNKNOWN #");
    expectTokens("x ? y",
                 {{TokenType::Identifier, "x"},
                  {TokenType::Unknown, "?"},
                  {TokenType::Identifier, "y"},
                  {TokenType::EndOfFile, ""}},
                 "UNKNOWN entre tokens");

    std::cout << "\n=== Casos límite ===\n";
    expectTokens(
        "x=", {{TokenType::Identifier, "x"}, {TokenType::Assign, ""}, {TokenType::EndOfFile, ""}},
        "x= sin espacio");
    expectTokens(
        "=x", {{TokenType::Assign, ""}, {TokenType::Identifier, "x"}, {TokenType::EndOfFile, ""}},
        "=x sin espacio");
    expectTokens("x;;y",
                 {{TokenType::Identifier, "x"},
                  {TokenType::Semicolon, ""},
                  {TokenType::Semicolon, ""},
                  {TokenType::Identifier, "y"},
                  {TokenType::EndOfFile, ""}},
                 "dos semicolons");
    expectTokens("((((",
                 {{TokenType::LeftParen, ""},
                  {TokenType::LeftParen, ""},
                  {TokenType::LeftParen, ""},
                  {TokenType::LeftParen, ""},
                  {TokenType::EndOfFile, ""}},
                 "cuatro LPAREN");

    std::cout << "\n=== Programa completo ===\n";
    expectTokens("$succ = Ln.Lf.Lx.f (n f x);",
                 {{TokenType::Macro, "succ"},
                  {TokenType::Assign, ""},
                  {TokenType::Lambda, ""},
                  {TokenType::Identifier, "n"},
                  {TokenType::Dot, ""},
                  {TokenType::Lambda, ""},
                  {TokenType::Identifier, "f"},
                  {TokenType::Dot, ""},
                  {TokenType::Lambda, ""},
                  {TokenType::Identifier, "x"},
                  {TokenType::Dot, ""},
                  {TokenType::Identifier, "f"},
                  {TokenType::LeftParen, ""},
                  {TokenType::Identifier, "n"},
                  {TokenType::Identifier, "f"},
                  {TokenType::Identifier, "x"},
                  {TokenType::RightParen, ""},
                  {TokenType::Semicolon, ""},
                  {TokenType::EndOfFile, ""}},
                 "programa $succ");

    expectTokens("main = @writenum($add @input() 2);",
                 {{TokenType::Identifier, "main"},
                  {TokenType::Assign, ""},
                  {TokenType::Io, "writenum"},
                  {TokenType::LeftParen, ""},
                  {TokenType::Macro, "add"},
                  {TokenType::Io, "input"},
                  {TokenType::LeftParen, ""},
                  {TokenType::RightParen, ""},
                  {TokenType::Number, "2"},
                  {TokenType::RightParen, ""},
                  {TokenType::Semicolon, ""},
                  {TokenType::EndOfFile, ""}},
                 "programa main");

    std::cout << "\n=== Ubicaciones ===\n";
    expectLocation("x\ny", 0, 1, 1, "primer token línea 1");
    expectLocation("x\ny", 1, 2, 1, "segundo token línea 2");
    expectLocation("x\ny", 2, 2, 2, "EOF en línea 2");

    std::cout << "\n=========================\n";
    std::cout << "Pasados: " << passCount << "\n";
    std::cout << "Fallados: " << failureCount << "\n";
    return failureCount > 0 ? 1 : 0;
}