#pragma once
#include "AST.h"
#include <map>
#include <set>
#include <optional>
#include <string>
#include <istream>
#include <iostream>
#include <stdexcept>
#include <variant>


class Evaluator {
private:
    Program program;
    std::map<std::string, Term> environment;
    std::istream& input;

    // Utility functions
    std::set<std::string> freeVars(const Term& term);
    std::string fresh_name(const std::string& base, const std::set<std::string>& used);
    bool alpha_eq(const Term& first, const Term& second);
    bool alpha_eq(const Term& first, const Term& second, std::map<std::string, std::string>& env);
    Term substitute(const Term& body, std::string param, const Term& replace);
    Term churchOf(int n);
    std::optional<int> asNumber(const Term& t);

    // Evaluates a term according to the specified strategy
    Term evalImpl(const Term& term, bool full, bool cbv);
    Term normalize(const Term& term);
    Term eval(const Term& term);
    Term eval(const Term& term, bool cbv);

    // Handles IO operations
    Term handle_write_term(const IO& io, bool full, bool cbv);
    Term handle_write_macro(const IO& io, bool full, bool cbv);
    Term handle_write_int(const IO& io, bool full, bool cbv);
    Term handle_write_char(const IO& io, bool full, bool cbv);
    
    Term handle_read_char(IO& io, bool full, bool cbv);
    Term handle_read_int(IO& io, bool full, bool cbv);

public:
    explicit Evaluator(const Program& prog, std::istream& in = std::cin);
    Term run();
};