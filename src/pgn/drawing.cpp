#include "pgn/drawing.hpp"

#include <algorithm>
#include <array>
#include <optional>

namespace tempo::pgn {
namespace {

constexpr std::string_view kCircles = "[%csl ";
constexpr std::string_view kArrows = "[%cal ";
constexpr std::array<char, 4> kColorLetters{'G', 'R', 'B', 'Y'};

struct Command {
    std::size_t begin = 0;
    std::size_t end = 0;
    std::string_view items;
    bool arrows = false;
};

std::optional<Command> nextCommand(std::string_view comment, std::size_t from) {
    const std::size_t circles = comment.find(kCircles, from);
    const std::size_t arrows = comment.find(kArrows, from);
    const std::size_t begin = std::min(circles, arrows);
    if (begin == std::string_view::npos) {
        return std::nullopt;
    }
    const std::size_t close = comment.find(']', begin);
    if (close == std::string_view::npos) {
        return std::nullopt;
    }
    const std::size_t items = begin + kArrows.size();
    return Command{begin, close + 1, comment.substr(items, close - items), begin == arrows};
}

std::optional<Drawing> drawingFrom(std::string_view item, bool arrow) {
    if (item.size() != (arrow ? 5U : 3U)) {
        return std::nullopt;
    }
    const auto letter = std::find(kColorLetters.begin(), kColorLetters.end(), item[0]);
    const auto from = tempo::core::squareFromString(item.substr(1, 2));
    const auto to = arrow ? tempo::core::squareFromString(item.substr(3, 2)) : from;
    if (letter == kColorLetters.end() || !from.has_value() || !to.has_value() || (arrow && from == to)) {
        return std::nullopt;
    }
    return Drawing{static_cast<DrawingColor>(letter - kColorLetters.begin()), *from, *to};
}

std::string commandText(std::string_view name, const std::vector<Drawing>& drawings, bool arrows) {
    std::string items;
    for (const Drawing& drawing : drawings) {
        if (drawing.isCircle() == arrows) {
            continue;
        }
        items += items.empty() ? "" : ",";
        items += kColorLetters[static_cast<std::size_t>(drawing.color)];
        items += tempo::core::squareToString(drawing.from);
        items += arrows ? tempo::core::squareToString(drawing.to) : "";
    }
    return items.empty() ? items : std::string(name) + items + "]";
}

std::string trimmed(const std::string& text) {
    const std::size_t begin = text.find_first_not_of(' ');
    return begin == std::string::npos ? std::string() : text.substr(begin, text.find_last_not_of(' ') - begin + 1);
}

}  // namespace

bool operator==(const Drawing& lhs, const Drawing& rhs) {
    return lhs.color == rhs.color && lhs.from == rhs.from && lhs.to == rhs.to;
}

std::vector<Drawing> drawingsFromComment(std::string_view comment) {
    std::vector<Drawing> drawings;
    std::size_t position = 0;
    while (const auto command = nextCommand(comment, position)) {
        std::string_view items = command->items;
        while (!items.empty()) {
            const std::size_t comma = std::min(items.find(','), items.size());
            std::string_view item = items.substr(0, comma);
            while (!item.empty() && item.front() == ' ') {
                item.remove_prefix(1);
            }
            while (!item.empty() && item.back() == ' ') {
                item.remove_suffix(1);
            }
            if (const auto drawing = drawingFrom(item, command->arrows)) {
                drawings.push_back(*drawing);
            }
            items.remove_prefix(std::min(comma + 1, items.size()));
        }
        position = command->end;
    }
    return drawings;
}

std::string commentWithDrawings(std::string_view comment, const std::vector<Drawing>& drawings) {
    std::string words;
    std::size_t position = 0;
    while (const auto command = nextCommand(comment, position)) {
        words += comment.substr(position, command->begin - position);
        position = command->end;
    }
    words = trimmed(words + std::string(comment.substr(position)));
    const std::string commands = commandText(kCircles, drawings, false) + commandText(kArrows, drawings, true);
    return commands.empty() || words.empty() ? commands + words : commands + " " + words;
}

}  // namespace tempo::pgn
