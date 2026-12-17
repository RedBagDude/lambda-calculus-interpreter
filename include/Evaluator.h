#pragma once
#include "AST.h"
#include <map>
#include <set>
#include <optional>
#include <string>
#include <istream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>



class Evaluator {
private:
    Program program;
    std::map<std::string, Term> environment;
    std::istream& input;

    struct NeedValue;
    struct NeedThunk;
    using NeedEnvironment = std::vector<std::shared_ptr<NeedThunk>>;

    // Utility functions
    Term open(const Term& t, int k, const Term& u);
    Term subst_fvar(const Term& t, const std::string& x, const Term& u);
    std::optional<int> asNumber(const Term& t);
    std::vector<int> asNumberList(const Term& term);
    std::string asByteString(const Term& term, const std::string& role, bool is_path);

    // Call-by-need evaluates closures against environments of shared lazy arguments.
    std::shared_ptr<NeedValue> evalNeed(
        const Term& term, const NeedEnvironment& env, int level
    );
    std::shared_ptr<NeedValue> forceNeed(const std::shared_ptr<NeedThunk>& thunk);
    Term quoteNeed(const std::shared_ptr<NeedValue>& value, int depth);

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
    Term handle_read_file(const IO& io, bool full, bool cbv);
    Term handle_write_file(const IO& io, bool full, bool cbv);
    Term handle_read_char(const IO& io, bool full, bool cbv);
    Term handle_read_int(const IO& io, bool full, bool cbv);

    std::shared_ptr<NeedValue> handle_write_term(
        const IO& io, const NeedEnvironment& env, int level
    );
    std::shared_ptr<NeedValue> handle_write_macro(
        const IO& io, const NeedEnvironment& env, int level
    );
    std::shared_ptr<NeedValue> handle_write_int(
        const IO& io, const NeedEnvironment& env, int level
    );
    std::shared_ptr<NeedValue> handle_write_char(
        const IO& io, const NeedEnvironment& env, int level
    );
    std::shared_ptr<NeedValue> handle_read_file(
        const IO& io, const NeedEnvironment& env, int level
    );
    std::shared_ptr<NeedValue> handle_write_file(
        const IO& io, const NeedEnvironment& env, int level
    );
    std::shared_ptr<NeedValue> handle_read_char(
        const IO& io, const NeedEnvironment& env, int level
    );
    std::shared_ptr<NeedValue> handle_read_int(
        const IO& io, const NeedEnvironment& env, int level
    );

public:
    explicit Evaluator(const Program& prog, std::istream& in = std::cin);
    Term run();
};