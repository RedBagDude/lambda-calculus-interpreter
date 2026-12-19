#pragma once

#include <cstddef>
#include <string>

/**
 * Preserves the original location and definition for a parsed term.
 */
struct SourceLocation {
    std::size_t line = 0;       ///< The 1-based source line, or zero when unavailable.
    std::size_t column = 0;     ///< The 1-based source column, or zero when unavailable.
    std::string definitionName; ///< The enclosing executable or macro definition.
    std::string sourceName;     ///< The original source file, if known.

    /**
     * Reports whether both line and column are available.
     */
    bool valid() const noexcept {
        return line != 0 && column != 0;
    }
};
