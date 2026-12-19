#pragma once

#include "SourceLocation.h"
#include "Token.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

/**
 * Converts source text into tokens while retaining original-source metadata.
 */
namespace lexer {
namespace detail {
/**
 * Consumes and returns a consecutive sequence of decimal digits.
 */
std::string getNumber(const std::string& input, std::size_t& position);

/**
 * Consumes and returns a consecutive identifier.
 */
std::string getIdentifier(const std::string& input, std::size_t& position);

/**
 * Skips a comment at the current position, returning EOF when it ends the input.
 */
std::optional<Token> skipComment(const std::string& input, std::size_t& position);

/**
 * Reads the next token, advancing the input position.
 */
Token getNextToken(const std::string& input, std::size_t& position);
} // namespace detail

/**
 * Tokenizes source text and assigns positions based on the text itself.
 */
std::vector<Token> tokenize(const std::string& input);

/**
 * Tokenizes expanded source and maps generated lines to their original sources.
 */
std::vector<Token> tokenize(const std::string& input,
                            const std::vector<SourceLocation>& lineLocations);
} // namespace lexer