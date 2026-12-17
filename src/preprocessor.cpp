#include "../include/preprocessor.h"

#include "../include/Lexer.h"
#include "../include/Parser.h"

#include <algorithm>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace {

struct ExpandedSource {
    std::string text;
    std::vector<SourceLocation> line_locations;
    SourceLocation eof_location;
};

std::string read_file(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("could not open insert file '" + path.string() + "'");
    }

    std::ostringstream contents;
    contents << file.rdbuf();
    if (file.bad()) {
        throw std::runtime_error("could not read insert file '" + path.string() + "'");
    }
    return contents.str();
}

void validate_header(const ExpandedSource& contents, const std::filesystem::path& path) {
    try {
        std::vector<SourceLocation> line_locations = contents.line_locations;
        if (contents.text.empty() || contents.text.back() == '\n') {
            line_locations.push_back(contents.eof_location);
        }
        Parser parser(Lexer::tokenize(contents.text, line_locations));
        const Program program = parser.parseProgram();
        for (const Definition& definition : program.definitions) {
            if (!definition.isMacro) {
                throw std::runtime_error("header contains a non-macro definition");
            }
        }
    } catch (const std::exception& error) {
        throw std::runtime_error("invalid lambda header '" + path.string() + "': " + error.what());
    }
}

ExpandedSource expand_source(const std::string& source, const std::filesystem::path& source_path,
                             std::vector<std::filesystem::path>& include_stack,
                             std::set<std::filesystem::path>& included_headers) {
    static const std::regex insert_pattern(R"rx(^[ \t]*insert[ \t]+"([^"]+)"[ \t]*;[ \t]*$)rx");
    static const std::regex insert_keyword_pattern(R"(^[ \t]*insert(?:[ \t]|$))");

    ExpandedSource result;
    const std::filesystem::path source_directory = source_path.parent_path();
    std::size_t line_number = 1;
    std::size_t line_start = 0;

    while (line_start < source.size()) {
        const std::size_t newline = source.find('\n', line_start);
        const bool has_newline = newline != std::string::npos;
        const std::size_t line_end = has_newline ? newline : source.size();
        const std::string line = source.substr(line_start, line_end - line_start);
        const std::string directive_line = !line.empty() && line.back() == '\r'
            ? line.substr(0, line.size() - 1)
            : line;

        std::smatch match;
        if (std::regex_match(directive_line, match, insert_pattern)) {
            const std::filesystem::path insert_path(match[1].str());
            if (insert_path.extension() != ".lbh") {
                throw std::runtime_error("insert file must have the .lbh extension: '" + insert_path.string() + "'");
            }

            const std::filesystem::path requested_path = insert_path.is_absolute()
                ? insert_path
                : source_directory / insert_path;
            std::error_code canonical_error;
            const std::filesystem::path resolved_path =
                std::filesystem::canonical(requested_path, canonical_error);
            if (canonical_error) {
                throw std::runtime_error("could not resolve insert file '" + requested_path.string()
                                         + "': " + canonical_error.message());
            }
            if (std::find(include_stack.begin(), include_stack.end(), resolved_path) != include_stack.end()) {
                throw std::runtime_error("recursive lambda header inclusion detected: '" + resolved_path.string() + "'");
            }

            if (included_headers.insert(resolved_path).second) {
                const std::string contents = read_file(resolved_path);
                include_stack.push_back(resolved_path);
                ExpandedSource expanded_contents;
                try {
                    expanded_contents = expand_source(
                        contents, resolved_path, include_stack, included_headers);
                } catch (...) {
                    include_stack.pop_back();
                    throw;
                }
                include_stack.pop_back();

                validate_header(expanded_contents, resolved_path);
                result.text += expanded_contents.text;
                result.line_locations.insert(
                    result.line_locations.end(),
                    expanded_contents.line_locations.begin(),
                    expanded_contents.line_locations.end()
                );
                if (has_newline && (expanded_contents.text.empty()
                                    || expanded_contents.text.back() != '\n')) {
                    if (expanded_contents.text.empty()) {
                        result.line_locations.push_back(SourceLocation{
                            line_number, 1, "", source_path.string()
                        });
                    }
                    result.text += '\n';
                }
            }
        } else {
            if (std::regex_search(directive_line, insert_keyword_pattern)) {
                throw std::runtime_error("malformed insert directive: " + directive_line);
            }
            result.text += line;
            result.line_locations.push_back(SourceLocation{
                line_number, 1, "", source_path.string()
            });
            if (has_newline) {
                result.text += '\n';
            }
        }

        if (!has_newline) {
            break;
        }
        line_start = newline + 1;
        ++line_number;
    }

    const std::size_t last_newline = source.rfind('\n');
    const std::size_t eof_line = static_cast<std::size_t>(
        std::count(source.begin(), source.end(), '\n') + 1);
    const std::size_t eof_column = source.empty() || source.back() == '\n'
        ? 1
        : (last_newline == std::string::npos
            ? source.size() + 1
            : source.size() - last_newline);
    result.eof_location = SourceLocation{
        eof_line, eof_column, "", source_path.string()
    };

    return result;
}

}

std::string preprocessor::process(const std::string& source, const std::filesystem::path& source_path,
                                  std::vector<SourceLocation>* line_locations) const {
    std::vector<std::filesystem::path> include_stack;
    std::set<std::filesystem::path> included_headers;
    ExpandedSource expanded = expand_source(source, source_path, include_stack, included_headers);
    if (line_locations) {
        *line_locations = std::move(expanded.line_locations);
        if (expanded.text.empty() || expanded.text.back() == '\n') {
            line_locations->push_back(std::move(expanded.eof_location));
        }
    }
    return std::move(expanded.text);
}
