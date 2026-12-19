#pragma once

#include "SourceLocation.h"

#include <filesystem>
#include <string>
#include <vector>

/**
 * Expands `insert` directives and validates included lambda headers.
 */
class Preprocessor {
  public:
    /**
     * Expands a source file and optionally returns original locations for its lines.
     */
    std::string process(const std::string& source, const std::filesystem::path& sourcePath,
                        std::vector<SourceLocation>* lineLocations = nullptr) const;
};
