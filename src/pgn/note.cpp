#include "pgn/note.hpp"

#include <algorithm>
#include <regex>

namespace tempo::pgn {
namespace {

std::string trimmed(const std::string& text) {
    const std::size_t begin = text.find_first_not_of(" \n\r\t");
    return begin == std::string::npos ? std::string()
                                      : text.substr(begin, text.find_last_not_of(" \n\r\t") - begin + 1);
}

/// A comment in two parts: its commands, and the words around them.
struct Parts {
    std::string commands;
    std::string words;
};

Parts partsOf(const std::string& comment) {
    static const std::regex engineNumbers(R"([+-]?(\d+\.\d+|M\d+|#-?\d+)?(/?\d+)?( ?\d+(\.\d+)?s)?)");
    Parts parts;
    std::size_t position = 0;
    while (position < comment.size()) {
        const std::size_t begin = std::min(comment.find("[%", position), comment.size());
        parts.words += comment.substr(position, begin - position);
        const std::size_t end = comment.find(']', begin);
        if (end == std::string::npos) {
            parts.words += comment.substr(begin);
            break;
        }
        parts.commands += comment.substr(begin, end - begin + 1U);
        position = end + 1U;
    }
    parts.words = trimmed(parts.words);
    if (parts.words.size() < 40U && parts.words.find('/') != std::string::npos &&
        std::regex_match(parts.words, engineNumbers)) {
        parts.commands += (parts.commands.empty() ? "" : " ") + parts.words;
        parts.words.clear();
    }
    return parts;
}

}  // namespace

std::string wordsOf(const std::vector<std::string>& comments) {
    std::string words;
    for (const std::string& comment : comments) {
        const std::string found = partsOf(comment).words;
        words += (words.empty() || found.empty() ? "" : " ") + found;
    }
    return words;
}

void setWords(std::vector<std::string>& comments, const std::string& words) {
    for (std::string& comment : comments) {
        comment = partsOf(comment).commands;
    }
    comments.erase(std::remove(comments.begin(), comments.end(), std::string()), comments.end());
    // A comment ends at the first closing brace, so there can't be one inside it.
    std::string safe = trimmed(words);
    std::replace(safe.begin(), safe.end(), '{', '(');
    std::replace(safe.begin(), safe.end(), '}', ')');
    if (!safe.empty()) {
        comments.push_back(safe);
    }
}

}  // namespace tempo::pgn
