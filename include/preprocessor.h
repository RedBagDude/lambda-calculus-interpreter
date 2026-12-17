#pragma once

#include "SourceLocation.h"

#include <filesystem>
#include <string>
#include <vector>

class preprocessor {
public:
    std::string process(const std::string& source, const std::filesystem::path& source_path,
                        std::vector<SourceLocation>* line_locations = nullptr) const;
};
