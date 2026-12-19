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

/** Holds expanded text together with its original source locations. */
struct ExpandedSource {
    std::string text;                          ///< Preprocessed source text.
    std::vector<SourceLocation> lineLocations; ///< Original file and line for each expanded line.
    SourceLocation eofLocation;                ///< Original location corresponding to end of input.
};

/** Reads a file completely and reports open or read failures. */
std::string readFile(const std::filesystem::path& path) {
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

/** Parses an expanded header and rejects executable definitions. */
void validateHeader(const ExpandedSource& contents, const std::filesystem::path& path) {
    try {
        std::vector<SourceLocation> lineLocations = contents.lineLocations;
        if (contents.text.empty() || contents.text.back() == '\n') {
            lineLocations.push_back(contents.eofLocation);
        }

        Parser parser(lexer::tokenize(contents.text, lineLocations));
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

/**
 * Expands insert directives recursively while preserving original line metadata
 * and preventing recursive or duplicate header inclusion.
 */
ExpandedSource expandSource(const std::string& source, const std::filesystem::path& sourcePath,
                            std::vector<std::filesystem::path>& includeStack,
                            std::set<std::filesystem::path>& includedHeaders) {
    static const std::regex insertPattern(R"rx(^[ \t]*insert[ \t]+"([^"]+)"[ \t]*;[ \t]*$)rx");
    static const std::regex insertKeywordPattern(R"(^[ \t]*insert(?:[ \t]|$))");

    ExpandedSource result;
    const std::filesystem::path sourceDirectory = sourcePath.parent_path();
    std::size_t lineNumber = 1;
    std::size_t lineStart = 0;

    while (lineStart < source.size()) {
        const std::size_t newline = source.find('\n', lineStart);
        const bool hasNewline = newline != std::string::npos;
        const std::size_t lineEnd = hasNewline ? newline : source.size();
        const std::string line = source.substr(lineStart, lineEnd - lineStart);
        const std::string directiveLine =
            !line.empty() && line.back() == '\r' ? line.substr(0, line.size() - 1) : line;

        std::smatch match;
        if (std::regex_match(directiveLine, match, insertPattern)) {
            const std::filesystem::path insertPath(match[1].str());
            if (insertPath.extension() != ".lbh") {
                throw std::runtime_error("insert file must have the .lbh extension: '" +
                                         insertPath.string() + "'");
            }

            const std::filesystem::path requestedPath =
                insertPath.is_absolute() ? insertPath : sourceDirectory / insertPath;
            std::error_code canonicalError;
            const std::filesystem::path resolvedPath =
                std::filesystem::canonical(requestedPath, canonicalError);
            if (canonicalError) {
                throw std::runtime_error("could not resolve insert file '" +
                                         requestedPath.string() + "': " + canonicalError.message());
            }
            if (std::find(includeStack.begin(), includeStack.end(), resolvedPath) !=
                includeStack.end()) {
                throw std::runtime_error("recursive lambda header inclusion detected: '" +
                                         resolvedPath.string() + "'");
            }

            if (includedHeaders.insert(resolvedPath).second) {
                const std::string headerSource = readFile(resolvedPath);
                includeStack.push_back(resolvedPath);
                ExpandedSource expandedHeader;
                try {
                    expandedHeader =
                        expandSource(headerSource, resolvedPath, includeStack, includedHeaders);
                } catch (...) {
                    includeStack.pop_back();
                    throw;
                }
                includeStack.pop_back();

                validateHeader(expandedHeader, resolvedPath);
                result.text += expandedHeader.text;
                result.lineLocations.insert(result.lineLocations.end(),
                                            expandedHeader.lineLocations.begin(),
                                            expandedHeader.lineLocations.end());
                if (hasNewline &&
                    (expandedHeader.text.empty() || expandedHeader.text.back() != '\n')) {
                    if (expandedHeader.text.empty()) {
                        result.lineLocations.push_back(
                            SourceLocation{lineNumber, 1, "", sourcePath.string()});
                    }
                    result.text += '\n';
                }
            }
        } else {
            if (std::regex_search(directiveLine, insertKeywordPattern)) {
                throw std::runtime_error("malformed insert directive: " + directiveLine);
            }

            result.text += line;
            result.lineLocations.push_back(SourceLocation{lineNumber, 1, "", sourcePath.string()});
            if (hasNewline) {
                result.text += '\n';
            }
        }

        if (!hasNewline) {
            break;
        }
        lineStart = newline + 1;
        ++lineNumber;
    }

    const std::size_t lastNewline = source.rfind('\n');
    const std::size_t eofLine =
        static_cast<std::size_t>(std::count(source.begin(), source.end(), '\n') + 1);
    const std::size_t eofColumn =
        source.empty() || source.back() == '\n'
            ? 1
            : (lastNewline == std::string::npos ? source.size() + 1 : source.size() - lastNewline);
    result.eofLocation = SourceLocation{eofLine, eofColumn, "", sourcePath.string()};

    return result;
}

} // namespace

/** Expands headers and optionally returns a source map for the expanded text. */
std::string Preprocessor::process(const std::string& source,
                                  const std::filesystem::path& sourcePath,
                                  std::vector<SourceLocation>* lineLocations) const {
    std::vector<std::filesystem::path> includeStack;
    std::set<std::filesystem::path> includedHeaders;
    ExpandedSource expanded = expandSource(source, sourcePath, includeStack, includedHeaders);
    if (lineLocations) {
        *lineLocations = std::move(expanded.lineLocations);
        if (expanded.text.empty() || expanded.text.back() == '\n') {
            lineLocations->push_back(std::move(expanded.eofLocation));
        }
    }
    return std::move(expanded.text);
}
