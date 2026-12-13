#include <iostream>
#include <string>
#include <vector>

#include "../include/Lexer.h"
#include "../include/Token.h"

int main() {
    std::string input = R"(-- ============================================================
-- Aventura de texto: La habitación oscura
-- Usa CPS para secuenciar IOs y Church lists para el estado.
-- ============================================================
-- Booleanos
$true  = Lx.Ly.x;
$false = Lx.Ly.y;
$if    = Lp.Lx.Ly.p x y;
)";

    std::vector<Token> tokens = Lexer::tokenize(input);

    for (const Token& token : tokens) {
        std::cout << tokentype_to_string(token.type) << " : " << token.value << "\n";
    }

    return 0;
}