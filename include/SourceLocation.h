#pragma once

#include <cstddef>
#include <string>

struct SourceLocation {
    std::size_t line = 0;
    std::size_t column = 0;
    std::string definition_name;
    std::string source_name;

    bool valid() const noexcept {
        return line != 0 && column != 0;
    }
};
