#pragma once

#include <string>
#include <vector>

namespace tempo::pgn {

/// The words that a person wrote in the comments of a move. Commands such as [%clk 0:03:00] and the numbers that
/// engines leave, such as "+0.35/14 1.2s", are not among them.
[[nodiscard]] std::string wordsOf(const std::vector<std::string>& comments);

/// Puts these words in the place of the ones that a person wrote. Everything else in the comments stays.
void setWords(std::vector<std::string>& comments, const std::string& words);

}  // namespace tempo::pgn
