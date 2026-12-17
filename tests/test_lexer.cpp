#include "../include/Token.h"
#include "../include/Lexer.h"
#include <iostream>
#include <string>
#include <vector>

int g_ok = 0, g_fail = 0;

void ok(const std::string& name) {
    ++g_ok;
    std::cout << "OK   [" << name << "]\n";
}

void fail(const std::string& name, const std::string& detail) {
    ++g_fail;
    std::cerr << "FAIL [" << name << "]: " << detail << "\n";
}

void expect_token(const Token& t, TokenType type, const std::string& value,
                  const std::string& name) {
    if (t.type != type) {
        fail(name, "esperaba tipo " + std::to_string((int)type)
                   + ", obtuve " + std::to_string((int)t.type));
        return;
    }
    if (t.value != value) {
        fail(name, "esperaba value '" + value + "', obtuve '" + t.value + "'");
        return;
    }
    ok(name);
}

void expect_tokens(const std::string& input,
                   const std::vector<std::pair<TokenType, std::string>>& expected,
                   const std::string& name) {

    auto tokens = Lexer::tokenize(input);

    if (tokens.size() != expected.size()) {
        fail(name + ": tamaño", "esperaba " + std::to_string(expected.size())
             + " tokens, obtuve " + std::to_string(tokens.size()));
        return;
    }

    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (tokens[i].type != expected[i].first) {
            fail(name + ": token " + std::to_string(i),
                 "esperaba tipo " + std::to_string((int)expected[i].first)
                 + ", obtuve " + std::to_string((int)tokens[i].type));
            return;
        }
        if (tokens[i].value != expected[i].second) {
            fail(name + ": token " + std::to_string(i),
                 "esperaba value '" + expected[i].second
                 + "', obtuve '" + tokens[i].value + "'");
            return;
        }
    }
    ok(name);
}

void expect_location(const std::string& input, std::size_t token_index,
                     std::size_t line, std::size_t column, const std::string& name) {
    const auto tokens = Lexer::tokenize(input);
    if (token_index >= tokens.size()) {
        fail(name, "no existe el token solicitado");
        return;
    }
    if (tokens[token_index].line != line || tokens[token_index].column != column) {
        fail(name, "esperaba línea " + std::to_string(line) + ", columna "
                   + std::to_string(column) + "; obtuve línea "
                   + std::to_string(tokens[token_index].line) + ", columna "
                   + std::to_string(tokens[token_index].column));
        return;
    }
    ok(name);
}

void expect_first_token(const std::string& input, TokenType type,
                        const std::string& value, const std::string& name) {
    const auto tokens = Lexer::tokenize(input);
    if (tokens.empty() || tokens.front().type != type || tokens.front().value != value) {
        fail(name, "el primer token no coincide con lo esperado");
        return;
    }
    ok(name);
}

int main() {
    std::cout << "\n=== Identificadores ===\n";
    expect_tokens("x",           {{TokenType::IDENTIFIER, "x"},          {TokenType::END_OF_FILE, ""}}, "identificador simple");
    expect_tokens("abc",         {{TokenType::IDENTIFIER, "abc"},        {TokenType::END_OF_FILE, ""}}, "identificador de 3 letras");
    expect_tokens("x1",          {{TokenType::IDENTIFIER, "x1"},         {TokenType::END_OF_FILE, ""}}, "identificador con dígito");
    expect_tokens("x_y",         {{TokenType::IDENTIFIER, "x_y"},        {TokenType::END_OF_FILE, ""}}, "identificador con underscore");
    expect_tokens("a1_b2_c3",    {{TokenType::IDENTIFIER, "a1_b2_c3"},   {TokenType::END_OF_FILE, ""}}, "identificador mixto");
    expect_tokens("x y",         {{TokenType::IDENTIFIER, "x"}, {TokenType::IDENTIFIER, "y"}, {TokenType::END_OF_FILE, ""}}, "dos identificadores");

    std::cout << "\n=== Números ===\n";
    expect_tokens("0",           {{TokenType::NUMBER, "0"},              {TokenType::END_OF_FILE, ""}}, "número 0");
    expect_tokens("42",          {{TokenType::NUMBER, "42"},             {TokenType::END_OF_FILE, ""}}, "número 42");
    expect_tokens("1234567890",  {{TokenType::NUMBER, "1234567890"},     {TokenType::END_OF_FILE, ""}}, "número largo");
    expect_tokens("42 7",        {{TokenType::NUMBER, "42"}, {TokenType::NUMBER, "7"}, {TokenType::END_OF_FILE, ""}}, "dos números");

    std::cout << "\n=== Lambda ===\n";
    expect_tokens("L",           {{TokenType::LAMBDA, ""},                     {TokenType::END_OF_FILE, ""}}, "lambda sola");
    expect_tokens("Lx.x",        {{TokenType::LAMBDA, ""}, {TokenType::IDENTIFIER, "x"}, {TokenType::DOT, ""}, {TokenType::IDENTIFIER, "x"}, {TokenType::END_OF_FILE, ""}}, "lambda Lx.x");
    expect_tokens("Lfoo.bar",    {{TokenType::LAMBDA, ""}, {TokenType::IDENTIFIER, "foo"}, {TokenType::DOT, ""}, {TokenType::IDENTIFIER, "bar"}, {TokenType::END_OF_FILE, ""}}, "lambda Lfoo.bar");

    std::cout << "\n=== Macros ===\n";
    expect_tokens("$foo",        {{TokenType::MACRO, "foo"},            {TokenType::END_OF_FILE, ""}}, "macro válida");
    expect_tokens("$a1_b2",      {{TokenType::MACRO, "a1_b2"},          {TokenType::END_OF_FILE, ""}}, "macro con dígitos y _");
    expect_tokens("$foo $bar",   {{TokenType::MACRO, "foo"}, {TokenType::MACRO, "bar"}, {TokenType::END_OF_FILE, ""}}, "dos macros");
    expect_tokens("$1foo",       {{TokenType::UNKNOWN, "$1foo"},        {TokenType::END_OF_FILE, ""}}, "macro inválida empieza por dígito");
    expect_tokens("$_foo",       {{TokenType::UNKNOWN, "$_foo"},        {TokenType::END_OF_FILE, ""}}, "macro inválida empieza por _");
    expect_tokens("$",           {{TokenType::UNKNOWN, "$"},            {TokenType::END_OF_FILE, ""}}, "macro vacía");

    std::cout << "\n=== IO ===\n";
    expect_tokens("@input",      {{TokenType::IO, "input"},             {TokenType::END_OF_FILE, ""}}, "IO válida");
    expect_tokens("@writeln",    {{TokenType::IO, "writeln"},           {TokenType::END_OF_FILE, ""}}, "IO writeln");
    expect_tokens("@a1_b2",      {{TokenType::IO, "a1_b2"},             {TokenType::END_OF_FILE, ""}}, "IO con dígitos y _");
    expect_tokens("@1foo",       {{TokenType::UNKNOWN, "@1foo"},        {TokenType::END_OF_FILE, ""}}, "IO inválida empieza por dígito");
    expect_tokens("@_foo",       {{TokenType::UNKNOWN, "@_foo"},        {TokenType::END_OF_FILE, ""}}, "IO inválida empieza por _");
    expect_tokens("@",           {{TokenType::UNKNOWN, "@"},            {TokenType::END_OF_FILE, ""}}, "IO vacía");
    expect_tokens("@readFile(\"file.txt\")",
                  {{TokenType::IO, "readFile"}, {TokenType::LPAREN, ""},
                   {TokenType::STRING, "file.txt"}, {TokenType::RPAREN, ""},
                   {TokenType::END_OF_FILE, ""}},
                  "ruta string para IO");
    expect_tokens("@readFile(path, continuation)",
                  {{TokenType::IO, "readFile"}, {TokenType::LPAREN, ""},
                   {TokenType::IDENTIFIER, "path"}, {TokenType::COMMA, ""},
                   {TokenType::IDENTIFIER, "continuation"}, {TokenType::RPAREN, ""},
                   {TokenType::END_OF_FILE, ""}},
                  "coma entre argumentos IO");

    std::cout << "\n=== Símbolos ===\n";
    expect_tokens("(",          {{TokenType::LPAREN, ""}, {TokenType::END_OF_FILE, ""}}, "LPAREN");
    expect_tokens(")",          {{TokenType::RPAREN, ""}, {TokenType::END_OF_FILE, ""}}, "RPAREN");
    expect_tokens(".",          {{TokenType::DOT, ""}, {TokenType::END_OF_FILE, ""}}, "DOT");
    expect_tokens("=",          {{TokenType::ASSIGN, ""}, {TokenType::END_OF_FILE, ""}}, "ASSIGN");
    expect_tokens(";",          {{TokenType::SEMICOLON, ""}, {TokenType::END_OF_FILE, ""}}, "SEMICOLON");
    expect_tokens(",",          {{TokenType::COMMA, ""}, {TokenType::END_OF_FILE, ""}}, "COMMA");
    expect_tokens("()",         {{TokenType::LPAREN, ""}, {TokenType::RPAREN, ""}, {TokenType::END_OF_FILE, ""}}, "paréntesis");
    expect_tokens("x = 42;",    {{TokenType::IDENTIFIER, "x"}, {TokenType::ASSIGN, ""}, {TokenType::NUMBER, "42"}, {TokenType::SEMICOLON, ""}, {TokenType::END_OF_FILE, ""}}, "asignación");

    std::cout << "\n=== Comentarios ===\n";
    expect_tokens("-- comentario",           {{TokenType::END_OF_FILE, ""}}, "comentario de línea");
    expect_tokens("-- comentario\nx",        {{TokenType::IDENTIFIER, "x"}, {TokenType::END_OF_FILE, ""}}, "comentario de línea y token");
    expect_tokens("/* comentario */",        {{TokenType::END_OF_FILE, ""}}, "comentario de bloque");
    expect_tokens("/* bloque\nmultilínea */ x",
                  {{TokenType::IDENTIFIER, "x"}, {TokenType::END_OF_FILE, ""}},
                  "comentario de bloque multilínea");
    expect_tokens("x /* comentario */ y",
                  {{TokenType::IDENTIFIER, "x"}, {TokenType::IDENTIFIER, "y"},
                   {TokenType::END_OF_FILE, ""}},
                  "comentario entre tokens");

    std::cout << "\n=== Strings ===\n";
    expect_tokens(R"("plain text")",
                  {{TokenType::STRING, "plain text"}, {TokenType::END_OF_FILE, ""}},
                  "string sin escapes");
    expect_tokens(R"("quote: \" slash: \\ line:\n tab:\t nul:\0")",
                  {{TokenType::STRING, std::string("quote: \" slash: \\ line:\n tab:\t nul:\0", 36)},
                   {TokenType::END_OF_FILE, ""}},
                  "escapes de string");
    expect_first_token(R"("bad\q")", TokenType::UNKNOWN,
                       "invalid string escape sequence '\\q'.", "escape desconocido rechazado");
    expect_tokens("\"unterminated",
                  {{TokenType::UNKNOWN, "unterminated string literal"},
                   {TokenType::END_OF_FILE, ""}},
                  "string sin cerrar");

    std::cout << "\n=== Whitespace ===\n";
    expect_tokens("",           {{TokenType::END_OF_FILE, ""}}, "vacío");
    expect_tokens("   ",        {{TokenType::END_OF_FILE, ""}}, "solo espacios");
    expect_tokens("\t\t",       {{TokenType::END_OF_FILE, ""}}, "solo tabs");
    expect_tokens("  x  ",      {{TokenType::IDENTIFIER, "x"}, {TokenType::END_OF_FILE, ""}}, "x con espacios");
    expect_tokens("x\ty",       {{TokenType::IDENTIFIER, "x"}, {TokenType::IDENTIFIER, "y"}, {TokenType::END_OF_FILE, ""}}, "x tab y");

    std::cout << "\n=== Caracteres desconocidos ===\n";
    expect_tokens("?",          {{TokenType::UNKNOWN, "?"}, {TokenType::END_OF_FILE, ""}}, "UNKNOWN ?");
    expect_tokens("#",          {{TokenType::UNKNOWN, "#"}, {TokenType::END_OF_FILE, ""}}, "UNKNOWN #");
    expect_tokens("x ? y",      {{TokenType::IDENTIFIER, "x"}, {TokenType::UNKNOWN, "?"}, {TokenType::IDENTIFIER, "y"}, {TokenType::END_OF_FILE, ""}}, "UNKNOWN entre tokens");

    std::cout << "\n=== Casos límite ===\n";
    expect_tokens("x=",         {{TokenType::IDENTIFIER, "x"}, {TokenType::ASSIGN, ""}, {TokenType::END_OF_FILE, ""}}, "x= sin espacio");
    expect_tokens("=x",         {{TokenType::ASSIGN, ""}, {TokenType::IDENTIFIER, "x"}, {TokenType::END_OF_FILE, ""}}, "=x sin espacio");
    expect_tokens("x;;y",       {{TokenType::IDENTIFIER, "x"}, {TokenType::SEMICOLON, ""}, {TokenType::SEMICOLON, ""}, {TokenType::IDENTIFIER, "y"}, {TokenType::END_OF_FILE, ""}}, "dos semicolons");
    expect_tokens("((((",       {{TokenType::LPAREN, ""}, {TokenType::LPAREN, ""}, {TokenType::LPAREN, ""}, {TokenType::LPAREN, ""}, {TokenType::END_OF_FILE, ""}}, "cuatro LPAREN");

    std::cout << "\n=== Programa completo ===\n";
    expect_tokens(
        "$succ = Ln.Lf.Lx.f (n f x);",
        {
            {TokenType::MACRO, "succ"},
            {TokenType::ASSIGN, ""},
            {TokenType::LAMBDA, ""},
            {TokenType::IDENTIFIER, "n"},
            {TokenType::DOT, ""},
            {TokenType::LAMBDA, ""},
            {TokenType::IDENTIFIER, "f"},
            {TokenType::DOT, ""},
            {TokenType::LAMBDA, ""},
            {TokenType::IDENTIFIER, "x"},
            {TokenType::DOT, ""},
            {TokenType::IDENTIFIER, "f"},
            {TokenType::LPAREN, ""},
            {TokenType::IDENTIFIER, "n"},
            {TokenType::IDENTIFIER, "f"},
            {TokenType::IDENTIFIER, "x"},
            {TokenType::RPAREN, ""},
            {TokenType::SEMICOLON, ""},
            {TokenType::END_OF_FILE, ""}
        },
        "programa $succ"
    );

    expect_tokens(
        "main = @writenum($add @input() 2);",
        {
            {TokenType::IDENTIFIER, "main"},
            {TokenType::ASSIGN, ""},
            {TokenType::IO, "writenum"},
            {TokenType::LPAREN, ""},
            {TokenType::MACRO, "add"},
            {TokenType::IO, "input"},
            {TokenType::LPAREN, ""},
            {TokenType::RPAREN, ""},
            {TokenType::NUMBER, "2"},
            {TokenType::RPAREN, ""},
            {TokenType::SEMICOLON, ""},
            {TokenType::END_OF_FILE, ""}
        },
        "programa main"
    );

    std::cout << "\n=== Ubicaciones ===\n";
    expect_location("x\ny", 0, 1, 1, "primer token línea 1");
    expect_location("x\ny", 1, 2, 1, "segundo token línea 2");
    expect_location("x\ny", 2, 2, 2, "EOF en línea 2");

    std::cout << "\n=========================\n";
    std::cout << "Pasados: " << g_ok << "\n";
    std::cout << "Fallados: " << g_fail << "\n";
    return g_fail > 0 ? 1 : 0;
}