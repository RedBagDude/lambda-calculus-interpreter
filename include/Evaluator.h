// ============================================================
// include/Evaluator.h
// ============================================================
#pragma once
#include "AST.h"
#include <map>
#include <set>
#include <optional>
#include <string>
#include <istream>
#include <iostream>

class Evaluator {
private:
    Program program;
    std::map<std::string, Term> environment;
    std::istream& input;

    std::set<std::string> freeVars(const Term& term);
    std::string fresh_name(const std::string& base, const std::set<std::string>& used);
    Term substitute(const Term& body, std::string param, const Term& replace);
    Term churchOf(int n);
    Term normalize(const Term& term);
    std::optional<int> asNumber(const Term& t);

public:
    explicit Evaluator(const Program& prog, std::istream& in = std::cin);
    Term run();
    Term eval(const Term& term);              // CBN (WHNF)
    Term eval(const Term& term, bool CBV);    // CBV (solo para @writeTerm, sin Z)
};