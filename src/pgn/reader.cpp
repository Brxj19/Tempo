#include "pgn/reader.hpp"

#include <algorithm>
#include <cctype>

namespace tempo::pgn {
namespace {

constexpr std::string_view kByteOrderMark = "\xEF\xBB\xBF";
constexpr std::string_view kNextGame = "\n[Event ";
constexpr std::size_t kMaxNagDigits = 3U;

bool isSpace(char ch) {
    return std::isspace(static_cast<unsigned char>(ch)) != 0;
}

bool isDigit(char ch) {
    return std::isdigit(static_cast<unsigned char>(ch)) != 0;
}

std::string_view trimmed(std::string_view text) {
    while (!text.empty() && isSpace(text.front())) {
        text.remove_prefix(1U);
    }
    while (!text.empty() && isSpace(text.back())) {
        text.remove_suffix(1U);
    }
    return text;
}

bool isResult(std::string_view token) {
    return token == "1-0" || token == "0-1" || token == "1/2-1/2" || token == "*";
}

int nagForSuffix(std::string_view suffix) {
    constexpr std::string_view kSuffixes[] = {"!", "?", "!!", "??", "!?", "?!"};
    for (std::size_t index = 0; index < std::size(kSuffixes); ++index) {
        if (suffix == kSuffixes[index]) {
            return static_cast<int>(index) + 1;
        }
    }
    return 0;
}

/// Signs such as "+-" or "=" stand between moves in some files, but they aren't moves.
bool looksLikeMove(std::string_view token) {
    return token == "0-0" || token == "0-0-0" ||
        std::any_of(token.begin(), token.end(), [](char ch) {
            return std::isalpha(static_cast<unsigned char>(ch)) != 0;
        }) ||
        token == "--";
}

class Reader {
public:
    explicit Reader(std::string_view text) : text_(text) {
        if (text_.substr(0, kByteOrderMark.size()) == kByteOrderMark) {
            position_ = kByteOrderMark.size();
        }
    }

    std::vector<RawGame> read() {
        while (position_ < text_.size()) {
            const char ch = text_[position_];
            if (isSpace(ch)) {
                ++position_;
            } else if (ch == '%' && (position_ == 0 || text_[position_ - 1U] == '\n')) {
                readLine();
            } else if (ch == '[') {
                readTag();
            } else if (ch == '{') {
                readComment();
            } else if (ch == ';') {
                ++position_;
                addComment(readLine());
            } else if (ch == '(' || ch == ')') {
                ++position_;
                beginMoves();
                game_.tokens.push_back({ch == '(' ? TokenKind::LParen : TokenKind::RParen, std::string(1, ch), 0});
                depth_ = std::max(0, depth_ + (ch == '(' ? 1 : -1));
            } else if (ch == ']' || ch == '}' || ch == '<' || ch == '>') {
                ++position_;
            } else {
                readWord();
            }
        }
        finishGame();
        return std::move(games_);
    }

private:
    std::string_view readLine() {
        const std::size_t end = std::min(text_.find('\n', position_), text_.size());
        const std::string_view line = text_.substr(position_, end - position_);
        position_ = end;
        return line;
    }

    void finishGame() {
        if (!game_.tags.empty() || !game_.tokens.empty() || game_.problem.has_value()) {
            games_.push_back(std::move(game_));
        }
        game_ = {};
        depth_ = 0;
        ended_ = false;
    }

    /// Moves after a result belong to a next game that has no tags.
    void beginMoves() {
        if (ended_) {
            finishGame();
        }
    }

    void reportProblem(std::string problem) {
        if (!game_.problem.has_value()) {
            game_.problem = std::move(problem);
        }
    }

    void readTag() {
        if (!game_.tokens.empty()) {
            finishGame();
        }
        ++position_;
        const std::size_t nameStart = position_;
        while (position_ < text_.size() && !isSpace(text_[position_]) && text_[position_] != '"' &&
               text_[position_] != ']') {
            ++position_;
        }
        TagPair tag;
        tag.name = std::string(text_.substr(nameStart, position_ - nameStart));
        while (position_ < text_.size() && text_[position_] != '\n' && isSpace(text_[position_])) {
            ++position_;
        }
        if (tag.name.empty() || position_ >= text_.size() || text_[position_] != '"') {
            reportProblem("A tag has no " + std::string(tag.name.empty() ? "name" : "value"));
            readLine();
            return;
        }

        ++position_;
        bool closed = false;
        while (position_ < text_.size() && text_[position_] != '\n') {
            const char ch = text_[position_++];
            if (ch == '\\' && position_ < text_.size() &&
                (text_[position_] == '"' || text_[position_] == '\\')) {
                tag.value.push_back(text_[position_++]);
            } else if (ch == '"' && endsTag()) {
                closed = true;
                break;
            } else if (ch != '\r') {
                tag.value.push_back(ch);
            }
        }
        if (!closed) {
            reportProblem("The tag " + tag.name + " has no end");
            return;
        }
        position_ = std::min(text_.find(']', position_), text_.size());
        if (position_ < text_.size()) {
            ++position_;
        }
        game_.tags.push_back(std::move(tag));
    }

    /// Quotes inside a value are often written without the backslash.
    [[nodiscard]] bool endsTag() const {
        std::size_t next = position_;
        while (next < text_.size() && text_[next] != '\n' && isSpace(text_[next])) {
            ++next;
        }
        return next < text_.size() && text_[next] == ']';
    }

    void readComment() {
        ++position_;
        const std::size_t end = text_.find('}', position_);
        if (end == std::string_view::npos) {
            beginMoves();
            reportProblem("A comment has no closing brace");
            const std::size_t next = text_.find(kNextGame, position_);
            position_ = next == std::string_view::npos ? text_.size() : next;
            return;
        }
        addComment(text_.substr(position_, end - position_));
        position_ = end + 1U;
    }

    void addComment(std::string_view comment) {
        std::string text;
        for (const char ch : trimmed(comment)) {
            if (!isSpace(ch)) {
                text.push_back(ch);
            } else if (text.back() != ' ') {
                text.push_back(' ');
            }
        }
        if (!ended_ && !text.empty()) {
            game_.tokens.push_back({TokenKind::Comment, std::move(text), 0});
        }
    }

    void readWord() {
        // "12." and "12..." may stand right in front of the move
        std::size_t next = position_;
        while (next < text_.size() && isDigit(text_[next])) {
            ++next;
        }
        if (next == text_.size() || isSpace(text_[next]) || text_[next] == '.') {
            while (next < text_.size() && text_[next] == '.') {
                ++next;
            }
            if (next > position_) {
                position_ = next;
                return;
            }
        }

        constexpr std::string_view kWordEnd = "{}()[];<> \t\r\n\v\f";
        const std::size_t end = std::min(text_.find_first_of(kWordEnd, position_), text_.size());
        std::string_view word = text_.substr(position_, end - position_);
        position_ = end;
        addWord(word);
    }

    void addWord(std::string_view word) {
        if (isResult(word)) {
            // A result inside a variation says nothing about the game
            if (depth_ == 0) {
                beginMoves();
                game_.tokens.push_back({TokenKind::Result, std::string(word), 0});
                ended_ = true;
            }
            return;
        }

        const std::size_t dollar = word.find('$');
        const std::string_view suffixAndMove = word.substr(0, dollar);
        const std::size_t lastOther = suffixAndMove.find_last_not_of("!?");
        const std::string_view move = suffixAndMove.substr(0, lastOther == std::string_view::npos ? 0U : lastOther + 1U);
        if (looksLikeMove(move) && move != "e.p." && move != "ep") {
            beginMoves();
            game_.tokens.push_back({TokenKind::Move, std::string(move), 0});
        }
        if (const int nag = nagForSuffix(suffixAndMove.substr(move.size())); nag != 0) {
            addNag(nag);
        }
        if (dollar != std::string_view::npos) {
            const std::string_view digits = word.substr(dollar + 1U);
            if (!digits.empty() && digits.size() <= kMaxNagDigits && std::all_of(digits.begin(), digits.end(), isDigit)) {
                addNag(std::stoi(std::string(digits)));
            }
        }
    }

    void addNag(int nag) {
        if (!ended_) {
            game_.tokens.push_back({TokenKind::Nag, "$" + std::to_string(nag), nag});
        }
    }

    std::string_view text_;
    std::size_t position_ = 0;
    std::vector<RawGame> games_;
    RawGame game_;
    int depth_ = 0;
    bool ended_ = false;
};

}  // namespace

std::vector<RawGame> readRawGames(std::string_view text) {
    return Reader(text).read();
}

std::optional<std::string> findTagValue(const std::vector<TagPair>& tags, std::string_view name) {
    const auto found = std::find_if(tags.begin(), tags.end(), [name](const TagPair& tag) { return tag.name == name; });
    return found == tags.end() ? std::nullopt : std::optional<std::string>(found->value);
}

}  // namespace tempo::pgn
