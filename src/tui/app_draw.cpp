#include "tui/app.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <utility>

#include "core/notation.hpp"

namespace tempo::tui {

namespace {

using tempo::core::Board;
using tempo::core::Move;
using tempo::core::makeSquare;
using tempo::core::Square;

const char* const kSolidPieces = "kqrbnp";
std::string solid(char piece) {
    static const char* const shapes[] = {"♚", "♛", "♜", "♝", "♞", "♟"};
    return shapes[std::string(kSolidPieces)
                      .find(static_cast<char>(std::tolower(static_cast<unsigned char>(piece))))];
}

}  // namespace

int App::button(int x, int y, const std::string& label, bool strong, std::function<void()> run) {
    Area area = {x, y, Screen::columns(label) + 2, 1};
    bool hot = hovered(area);
    Color back = strong ? theme().accent : theme().card;
    if (hot) {
        back = mix(back, rgb(0xffffff), 0.12);
    }
    screen_.fill(area, back);
    screen_.write(x + 1, y, label, strong ? theme().onAccent : theme().text, strong);
    buttons_.push_back({area, std::move(run)});
    return area.right();
}

void App::drawTop() {
    int width = screen_.width();
    screen_.fill({0, 0, width, 1}, theme().bar);
    screen_.write(1, 0, "♞", theme().accent);
    screen_.write(3, 0, "Tempo", theme().text, true);
    int x = button(10, 0, "1 Play", tab_ == Tab::play, [this] { setTab(Tab::play); });
    x = button(x + 1, 0, "2 Analysis", tab_ == Tab::analysis, [this] { setTab(Tab::analysis); });

    std::string level = "Level " + std::to_string(level_ + 1);
    int right = width - Screen::columns(level) - 3;
    if (tab_ == Tab::play && computerPlays() && right > x) {
        button(right, 0, level, false, [this] {
            level_ = (level_ + 1) % kLevels.size();
            changeLevel(0);
        });
        right -= 2;
    } else {
        right = width - 1;
    }
    std::string title =
        state_.game.white + " - " + state_.game.black + (state_.unsaved ? " (not saved)" : "");
    int space = right - x - 3;
    if (space > 12) {
        int columns = std::min(space, Screen::columns(title));
        screen_.write(right - columns, 0, title, theme().soft, false, columns);
    }
}

void App::drawBottom() {
    int y = screen_.height() - 1, x = 1;
    screen_.fill({0, y, screen_.width(), 1}, theme().bar);
    // help and all commands have to fit even in a narrow window
    std::vector<size_t> shown, last;
    for (size_t i = 0; i < commands_.size(); i++) {
        if (commands_[i].hint) {
            (commands_[i].name == "All commands" || commands_[i].name == "Help" ? last : shown).push_back(i);
        }
    }
    auto columns = [&](size_t i) {
        return Screen::columns(commands_[i].keyName) + Screen::columns(commands_[i].hint) + 3;
    };
    int reserved = 0;
    for (size_t i : last) {
        reserved += columns(i);
    }
    while (!shown.empty()) {
        int total = reserved;
        for (size_t i : shown) {
            total += columns(i);
        }
        if (total <= screen_.width()) {
            break;
        }
        shown.pop_back();
    }
    shown.insert(shown.end(), last.begin(), last.end());
    for (size_t i : shown) {
        Area area = {x - 1, y, columns(i), 1};
        if (hovered(area)) {
            screen_.fill(area, theme().card);
        }
        screen_.write(x, y, commands_[i].keyName, theme().accent, true);
        screen_.write(x + Screen::columns(commands_[i].keyName) + 1, y, commands_[i].hint, theme().soft);
        buttons_.push_back({area, [this, i] { runCommand(i); }});
        x += columns(i);
    }
}

Score App::shownScore() const {
    // the last known one while a new position has none yet
    for (int ply = state_.view; ply >= 0; ply--) {
        if (state_.scores[static_cast<size_t>(ply)].known) {
            return state_.scores[static_cast<size_t>(ply)];
        }
    }
    return Score();
}

std::string App::status() const {
    static const char* const wheel[] = {"◐", "◓", "◑", "◒"};
    std::string ending = state_.game.ending(state_.view);
    if (!ending.empty()) {
        return ending;
    }
    const Board& position = state_.game.at(state_.view);
    std::string side = whiteToMove(position) ? "White" : "Black";
    std::string check = position.isInCheck(position.sideToMove()) ? ", check!" : "";
    if (state_.view > 0) {
        size_t made = static_cast<size_t>(state_.view) - 1;
        const std::string& mark = state_.marks[made];
        if (!mark.empty()) {
            if (const auto& better = state_.bests[made]) {
                return state_.game.san(state_.view - 1) +
                       (mark == "??"     ? " was a blunder"
                           : mark == "?" ? " was a mistake"
                                         : " was inaccurate") +
                       ", better was " + moveToSan(*better, state_.game.at(state_.view - 1));
            }
        }
    }
    if (hintWanted_) {
        return std::string(wheel[spinner_ % 4]) + " Looking for a hint";
    }
    if (hint_) {
        return "Hint: " + moveToSan(*hint_, position);
    }
    if (state_.view < state_.game.length()) {
        return "Move " + std::to_string(state_.view) + " of " + std::to_string(state_.game.length()) + ", " +
               side + " to move";
    }
    if (tab_ == Tab::play && computerPlays()) {
        if (humansTurn()) {
            return "Your move" + check;
        }
        return engineFailed_ ? "The engine is not running"
                             : std::string(wheel[spinner_ % 4]) + " " + engineName_ + " is thinking";
    }
    return side + " to move" + check;
}

void App::drawPlayer(int x, int y, int width, bool white) {
    const Board& position = state_.game.at(state_.view);
    bool turn = whiteToMove(position) == white && state_.game.ending(state_.view).empty();
    screen_.write(x, y, turn ? "●" : "○", turn ? theme().green : theme().faint);
    std::string name = white ? state_.game.white : state_.game.black;
    int nameWidth = std::min(Screen::columns(name), width / 2);
    screen_.write(x + 2, y, name, turn ? theme().text : theme().soft, turn, nameWidth);

    // what this side is ahead by, piece by piece
    static const int worth[] = {0, 9, 5, 3, 3, 1};
    int balance = 0;
    std::string extra;
    for (size_t type = 1; type < 6; type++) {
        char small = kSolidPieces[type], big = static_cast<char>(std::toupper(small));
        auto count = [&](char piece) {
            int found = 0;
            for (int index = 0; index < 64; ++index) {
                if (pieceOn(position, static_cast<Square>(index)) == piece) {
                    ++found;
                }
            }
            return found;
        };
        int difference = (count(big) - count(small)) * (white ? 1 : -1);
        balance += difference * worth[type];
        for (int i = 0; i < difference; i++) {
            extra += solid(small);
        }
    }
    if (balance > 0) {
        extra += " +" + std::to_string(balance);
    }
    int at = x + 4 + nameWidth;
    screen_.write(at, y, extra, theme().faint, false, x + width - at);
}

// Squares as large as the space allows, about as high as wide
Area App::squareSize(int width, int height) const {
    static const Area sizes[] = {
        {0, 0, 11, 5}, {0, 0, 9, 4}, {0, 0, 7, 3}, {0, 0, 5, 2}, {0, 0, 4, 2}, {0, 0, 3, 1}};
    for (const Area& size : sizes) {
        // a character can't stand in the middle of four rows
        if (size.h == 4 && !(pictures_ && picturesPossible_)) {
            continue;
        }
        if (size.w * 8 + 7 <= width && size.h * 8 + 4 <= height) {
            return size;
        }
    }
    return sizes[5];
}

// A piece without pictures: its character on a white or black tile. Some terminals change the color of
// characters that are hard to read, so a white piece on a light square could turn black without the tile.
void App::drawTile(Area cell, char piece) {
    Color tile = isWhite(piece) ? theme().whitePiece : theme().blackPiece;
    Color ink = isWhite(piece) ? theme().blackPiece : theme().whitePiece;
    int x = cell.x + (cell.w - 1) / 2, y = cell.y + (cell.h - 1) / 2;
    int reach = cell.w >= 11 ? 3 : cell.w >= 7 ? 2 : cell.w >= 5 ? 1 : 0;
    if (reach == 3) {
        screen_.fill({x - 3, y - 1, 7, 3}, tile);
    } else {
        screen_.fill({x - reach, y, reach * 2 + 1, 1}, tile);
    }
    if (reach == 2) {
        screen_.write(x - 2, y - 1, "▄▄▄▄▄", tile);
        screen_.write(x - 2, y + 1, "▀▀▀▀▀", tile);
    }
    screen_.write(x, y, solid(piece), ink, true);
}

void App::drawBoard(Area area) {
    const Board& position = state_.game.at(state_.view);
    Area size = squareSize(area.w, area.h);
    int width = size.w * 8, height = size.h * 8;
    int left = area.x + (area.w - width - 5) / 2 + 5, top = area.y + (area.h - height - 4) / 2 + 2;

    std::string text = status();
    bool important = !state_.game.ending(state_.view).empty() || position.isInCheck(position.sideToMove());
    screen_.write(left, top - 2, text, important ? theme().yellow : theme().text, true, area.right() - left);
    drawPlayer(left, top - 1, width, flipped_);
    drawPlayer(left, top + height + 1, width, !flipped_);

    // evaluation bar, in half rows
    double share = shownScore().whiteShare();
    int whiteHalves = static_cast<int>(share * height * 2 + 0.5);
    Color whiteSide = rgb(0xe8e8ee), blackSide = mix(theme().card, rgb(0x000000), 0.2);
    for (int row = 0; row < height; row++) {
        int fromWhite = flipped_ ? row : height - 1 - row;
        bool near = whiteHalves > fromWhite * 2, far = whiteHalves > fromWhite * 2 + 1;
        Area cell = {left - 5, top + row, 2, 1};
        screen_.fill(cell, near && far ? whiteSide : blackSide);
        if (near && !far) {
            screen_.write(cell.x, cell.y, flipped_ ? "▀▀" : "▄▄", whiteSide);
        }
    }

    std::vector<Square> targets;
    if (selected_ != Square::None) {
        for (const Move& move : position.legalMoves()) {
            if (move.from == selected_) {
                targets.push_back(move.to);
            }
        }
    }
    const Square checked = position.isInCheck(position.sideToMove())
                               ? position.kingSquare(position.sideToMove()).value_or(Square::None)
                               : Square::None;
    std::optional<Move> advice = hint_;
    if (!advice && tab_ == Tab::analysis && infoPly_ == state_.view && !info_.pv.empty()) {
        advice = info_.pv.front();
    }

    for (int row = 0; row < 8; row++) {
        int rank = flipped_ ? row : 7 - row;
        screen_.write(left - 2, top + row * size.h + (size.h - 1) / 2,
            std::string(1, static_cast<char>('1' + rank)), theme().soft);
        for (int column = 0; column < 8; column++) {
            const int file = flipped_ ? 7 - column : column;
            const Square square = makeSquare(file, rank);
            Area cell = {left + column * size.w, top + row * size.h, size.w, size.h};
            const char piece = pieceOn(position, square);
            Color back = (file + rank) & 1 ? theme().lightSquare : theme().darkSquare;
            if (state_.view > 0 && (state_.game.move(state_.view - 1).from == square ||
                                       state_.game.move(state_.view - 1).to == square)) {
                back = mix(back, theme().yellow, 0.45);
            }
            if (advice && (advice->from == square || advice->to == square)) {
                back = mix(back, theme().green, 0.5);
            }
            if (square == checked) {
                back = mix(back, theme().red, 0.75);
            }
            if (square == selected_) {
                back = mix(back, theme().accent, 0.8);
            }
            bool target = std::find(targets.begin(), targets.end(), square) != targets.end();
            if (target && piece) {
                back = mix(back, theme().red, 0.5);
            }
            if (popup_ == Popup::none && hovered(cell)) {
                back = mix(back, rgb(0xffffff), 0.12);
            }
            screen_.fill(cell, back);

            int middleX = cell.x + (size.w - 1) / 2, middleY = cell.y + (size.h - 1) / 2;
            if (piece && pictures_ && picturesPossible_ && size.h >= 2) {
                // an image may hide the frame of the cursor, so the square shows it as well
                if (cursorShown_ && square == cursor_) {
                    back = mix(back, theme().onAccent, 0.35);
                }
                screen_.fill(cell, back);
                screen_.placePiece(cell, piece, back);
            } else if (piece) {
                drawTile(cell, piece);
            } else if (target) {
                screen_.write(middleX, middleY, "●", mix(back, theme().blackPiece, 0.6));
            }

            if (cursorShown_ && square == cursor_) {
                Color frame = theme().onAccent;
                if (size.h >= 3) {
                    screen_.write(cell.x, cell.y, "┏", frame, true);
                    screen_.write(cell.right() - 1, cell.y, "┓", frame, true);
                    screen_.write(cell.x, cell.bottom() - 1, "┗", frame, true);
                    screen_.write(cell.right() - 1, cell.bottom() - 1, "┛", frame, true);
                } else {
                    screen_.write(cell.x, middleY, "[", frame, true);
                    screen_.write(cell.right() - 1, middleY, "]", frame, true);
                }
            }
            buttons_.push_back({cell, [this, square] {
                                    cursor_ = square;
                                    trySquare(square);
                                }});
        }
    }
    for (int column = 0; column < 8; column++) {
        screen_.write(left + column * size.w + (size.w - 1) / 2, top + height,
            std::string(1, static_cast<char>('a' + (flipped_ ? 7 - column : column))), theme().soft);
    }
}

void App::drawMoves(Area area) {
    screen_.write(area.x + 1, area.y, "MOVES", theme().faint, true);
    std::string count = std::to_string(state_.view) + "/" + std::to_string(state_.game.length());
    screen_.write(area.right() - 1 - Screen::columns(count), area.y, count, theme().faint);
    if (state_.game.length() == 0) {
        screen_.write(area.x + 1, area.y + 2, "Click a piece and a square,", theme().soft, false, area.w - 2);
        screen_.write(area.x + 1, area.y + 3, "or press m to type a move.", theme().soft, false, area.w - 2);
        return;
    }

    // Black may move first in a position that was set up
    int offset = whiteToMove(state_.game.at(0)) ? 0 : 1;
    int rows = (state_.game.length() + offset + 1) / 2, room = area.h - 1;
    int current = std::max(0, state_.view - 1 + offset) / 2;
    int first = std::clamp(current - room / 2, 0, std::max(0, rows - room));
    int column = (area.w - 6) / 2;
    for (int row = first; row < std::min(rows, first + room); row++) {
        int y = area.y + 1 + row - first;
        std::string number = std::to_string(state_.game.at(0).fullmoveNumber() + row) + ".";
        screen_.write(area.x + 5 - static_cast<int>(number.size()), y, number, theme().faint);
        for (int side : {0, 1}) {
            int ply = row * 2 + side - offset;
            if (ply < 0 || ply >= state_.game.length()) {
                continue;
            }
            const std::string& mark = state_.marks[static_cast<size_t>(ply)];
            Area cell = {area.x + 6 + side * column, y, column - (side ? 1 : 0), 1};
            bool currentMove = ply == state_.view - 1;
            if (currentMove) {
                screen_.fill(cell, theme().picked);
            } else if (hovered(cell)) {
                screen_.fill(cell, theme().card);
            }
            Color color = mark == "??"   ? theme().red
                          : mark == "?"  ? theme().yellow
                          : mark == "?!" ? theme().cyan
                          : currentMove  ? theme().text
                                         : theme().soft;
            screen_.write(cell.x + 1, y, state_.game.san(ply) + mark, color, currentMove, cell.w - 1);
            buttons_.push_back({cell, [this, ply] { goTo(ply + 1); }});
        }
    }
}

void App::drawEngine(Area area) {
    int x = area.x + 1, width = area.w - 2;
    screen_.write(x, area.y, "ENGINE", theme().faint, true);
    bool busy = job_ == Job::review || job_ == Job::analyse || job_ == Job::reply;
    std::string state = engineFailed_         ? "not running"
                        : job_ == Job::review ? "reviewing " + std::to_string(reviewPly_) + "/" +
                                                    std::to_string(state_.game.length())
                        : job_ == Job::analyse ? "analysing"
                        : job_ == Job::none    ? "idle"
                                               : "thinking";
    screen_.write(area.right() - 1 - Screen::columns(state), area.y, state,
        engineFailed_ ? theme().red
        : busy        ? theme().green
                      : theme().faint);

    Score score = shownScore();
    std::string meaning = !score.known        ? ""
                          : score.mate        ? (score.value > 0 ? "White mates" : "Black mates")
                          : score.value > 60  ? "White is better"
                          : score.value < -60 ? "Black is better"
                                              : "About equal";
    if (!score.mate && std::abs(score.value) > 300) {
        meaning = score.value > 0 ? "White is winning" : "Black is winning";
    }
    if (std::abs(score.value) >= 10000) {
        meaning = "Checkmate";
    }
    screen_.write(x, area.y + 1, score.text(), theme().text, true);
    screen_.write(x + 8, area.y + 1, meaning, theme().soft, false, width - 8);

    if (infoPly_ < 0 || !info_.depth) {
        return;
    }
    char numbers[64];
    double seconds = static_cast<double>(std::max<std::uint64_t>(1, info_.timeMs.value_or(1))) / 1000;
    std::snprintf(numbers, sizeof(numbers), "depth %d  %.1f million/s", *info_.depth,
        static_cast<double>(info_.nodes.value_or(0)) / seconds / 1e6);
    screen_.write(x, area.y + 2, numbers, theme().faint, false, width);
    if (tab_ == Tab::play) {
        screen_.write(x, area.y + 3, "Its plan is hidden in games.", theme().faint, false, width);
        return;
    }
    if (job_ != Job::analyse) {
        return;
    }

    // the best line, broken between moves
    std::string line = lineToSan(state_.game.at(infoPly_), info_.pv, 16), row;
    int y = area.y + 3;
    for (size_t at = 0; at < line.size() && y < area.bottom();) {
        size_t end = std::min(line.find(' ', at), line.size());
        std::string word = line.substr(at, end - at);
        if (static_cast<int>(row.size() + word.size()) + 1 > width) {
            screen_.write(x, y++, row, theme().text);
            row.clear();
        }
        row += (row.empty() ? "" : " ") + word;
        at = end + 1;
    }
    if (y < area.bottom()) {
        screen_.write(x, y, row, theme().text);
    }
}

void App::drawGraph(Area area) {
    screen_.write(area.x + 1, area.y, "GAME", theme().faint, true);
    static const char* const bars[] = {" ", "▁", "▂", "▃", "▄", "▅", "▆", "▇", "█"};
    int width = area.w - 2, height = area.h - 1, positions = state_.game.length() + 1;
    Area box = {area.x + 1, area.y + 1, width, height};
    screen_.fill(box, theme().field);
    Score score;  // positions without one show the last known one
    int next = 0;
    for (int column = 0; column < width; column++) {
        // short games get wide columns, and the empty part shows how the game fills up
        int ply = positions <= 20 ? column * 20 / width : column * positions / width;
        if (ply >= positions) {
            break;
        }
        for (; next <= ply; next++) {
            if (state_.scores[static_cast<size_t>(next)].known) {
                score = state_.scores[static_cast<size_t>(next)];
            }
        }
        bool here = ply == state_.view;
        if (here) {
            screen_.fill({box.x + column, box.y, 1, height}, theme().picked);
        }
        if (score.known) {
            int filled = static_cast<int>(score.whiteShare() * height * 8 + 0.5);
            for (int row = 0; row < height; row++) {
                screen_.write(box.x + column, box.bottom() - 1 - row,
                    bars[std::clamp(filled - row * 8, 0, 8)], here ? theme().accent : theme().soft);
            }
        }
        buttons_.push_back({{box.x + column, box.y, 1, height}, [this, ply] { goTo(ply); }});
    }
}

Area App::popupFrame(int width, int height, const std::string& title) {
    screen_.tint({0, 0, screen_.width(), screen_.height()}, rgb(0x05060c), 0.5);
    buttons_.clear();
    buttons_.push_back({{0, 0, screen_.width(), screen_.height()}, [this] { popup_ = Popup::none; }});
    width = std::min(width, screen_.width());
    height = std::min(height, screen_.height());
    Area area = {(screen_.width() - width) / 2, std::max(0, (screen_.height() - height) / 3), width, height};
    screen_.removePieces(area);
    screen_.fill(area, theme().popup);
    screen_.outline(area, theme().accent);
    screen_.write(area.x + 2, area.y, " " + title + " ", theme().accent, true);
    buttons_.push_back({area, [] {}});  // clicks inside don't close it
    return area;
}

void App::drawField(Area area, const std::string& text) {
    screen_.fill(area, theme().field);
    // the end of a long text is where the typing happens
    std::string shown = text;
    while (Screen::columns(shown) > area.w - 3) {
        shown.erase(0, 1);
        while (!shown.empty() && (shown[0] & 0xC0) == 0x80) {
            shown.erase(0, 1);
        }
    }
    screen_.write(area.x + 1, area.y, shown, theme().text);
    screen_.write(area.x + 1 + Screen::columns(shown), area.y, "█", theme().accent);
}

void App::drawPopup() {
    if (popup_ == Popup::palette) {
        auto found = foundCommands();
        int rows = std::min(14, screen_.height() - 6);
        Area area = popupFrame(56, rows + 4, "Commands");
        drawField({area.x + 2, area.y + 1, area.w - 4, 1}, typed_);
        if (found.empty()) {
            screen_.write(area.x + 3, area.y + 3, "No command has this name", theme().soft);
        }
        int first = std::max(0, static_cast<int>(picked_) - rows + 1);
        for (int row = 0; row < rows && first + row < static_cast<int>(found.size()); row++) {
            size_t index = static_cast<size_t>(first + row);
            const Command& command = commands_[found[index]];
            Area line = {area.x + 1, area.y + 3 + row, area.w - 2, 1};
            if (index == picked_) {
                screen_.fill(line, theme().picked);
            } else if (hovered(line)) {
                screen_.fill(line, theme().card);
            }
            screen_.write(line.x + 2, line.y, command.name, theme().text, index == picked_);
            screen_.write(
                line.right() - 2 - Screen::columns(command.keyName), line.y, command.keyName, theme().accent);
            buttons_.push_back({line, [this, i = found[index]] { runCommand(i); }});
        }
    } else if (popup_ == Popup::engines) {
        const int rows = std::min(static_cast<int>(engines_.size()) + 1, std::max(1, screen_.height() - 7));
        Area area = popupFrame(60, rows + 5, "Engines");
        const int first = std::max(0, static_cast<int>(picked_) - rows + 1);
        for (int row = 0; row < rows; row++) {
            const size_t index = static_cast<size_t>(first + row);
            const bool adds = index >= engines_.size();
            Area line = {area.x + 1, area.y + 1 + row, area.w - 2, 1};
            if (index == picked_) {
                screen_.fill(line, theme().picked);
            } else if (hovered(line)) {
                screen_.fill(line, theme().card);
            }
            const std::string name = adds ? "Add an engine..." : engineTitle(engines_[index]);
            screen_.write(
                line.x + 2, line.y, name, adds ? theme().accent : theme().text, index == picked_, line.w - 4);
            buttons_.push_back({line, [this, index] { pickEngine(index); }});
        }
        screen_.write(area.x + 3, area.bottom() - 3, "Tempo's desktop app shows the same list.", theme().soft,
            false, area.w - 5);
        screen_.write(
            area.x + 3, area.bottom() - 2, "Enter chooses  Esc closes", theme().faint, false, area.w - 5);
    } else if (popup_ == Popup::help) {
        // two columns when there is room, one otherwise
        int count = static_cast<int>(commands_.size()) + 2;
        bool wide = screen_.width() >= 92;
        int rows = std::min(wide ? (count + 1) / 2 : count, screen_.height() - 5);
        Area area = popupFrame(wide ? 90 : 48, rows + 4, "Help");
        for (int i = 0; i < count && i < rows * (wide ? 2 : 1); i++) {
            int x = area.x + 2 + (i / rows) * 44, y = area.y + 1 + i % rows;
            std::string key = i == 0   ? "Arrows"
                              : i == 1 ? "Enter"
                                       : commands_[static_cast<size_t>(i) - 2].keyName;
            std::string name = i == 0   ? "Move the cursor on the board"
                               : i == 1 ? "Pick a piece, then its square"
                                        : commands_[static_cast<size_t>(i) - 2].name;
            screen_.write(x, y, key, theme().accent, true);
            screen_.write(x + 8, y, name, theme().text, false, wide ? 35 : 36);
        }
        screen_.write(area.x + 2, area.bottom() - 2, "The mouse works everywhere too.  Esc closes this.",
            theme().soft, false, area.w - 4);
    } else if (popup_ == Popup::newGame) {
        static const char* const sides[] = {"White", "Black", "Random", "Both sides (two players)"};
        static const char* const starts[] = {"Normal", "This position"};
        Area area = popupFrame(54, 10, "New game");
        const std::string names[] = {"You play", "Level", "Start"};
        const std::string values[] = {sides[newSide_], kLevels[level_].name, starts[newStart_]};
        for (size_t row = 0; row < 3; row++) {
            Area line = {area.x + 1, area.y + 2 + static_cast<int>(row), area.w - 2, 1};
            if (row == picked_) {
                screen_.fill(line, theme().picked);
            }
            screen_.write(line.x + 2, line.y, names[row], theme().soft);
            screen_.write(line.x + 13, line.y, "◀", theme().accent);
            screen_.write(line.x + 15, line.y, values[row], theme().text, true, line.w - 20);
            screen_.write(line.right() - 3, line.y, "▶", theme().accent);
            auto change = [this, row](int by) {
                picked_ = row;
                changeNewGameRow(by);
            };
            buttons_.push_back({line, [change] { change(1); }});
            buttons_.push_back({{line.x + 12, line.y, 3, 1}, [change] { change(-1); }});
        }
        button(area.x + 3, area.y + 6, "Start", true, [this] { startNewGame(); });
        if (picked_ == 3) {
            screen_.write(area.x + 1, area.y + 6, "▶", theme().accent);
        }
        screen_.write(area.x + 2, area.y + 8, "Arrows change  Enter starts  Esc cancels", theme().faint,
            false, area.w - 4);
    } else if (popup_ == Popup::input) {
        static const char* const titles[] = {
            "Your move", "Set up a position", "Open a game", "Save the game", "Add an engine"};
        static const char* const helps[] = {"For example e4, Nf3, exd5, O-O, e8=Q", "Paste a FEN",
            "Path of a PGN file", "File name", "Path of a UCI engine, for example Stockfish"};
        int kind = static_cast<int>(input_);
        Area area = popupFrame(input_ == Input::move ? 46 : 76, 6, titles[kind]);
        drawField({area.x + 2, area.y + 2, area.w - 4, 1}, typed_);
        bool wrong = !inputError_.empty();
        screen_.write(area.x + 2, area.y + 4, wrong ? inputError_ : helps[kind],
            wrong ? theme().red : theme().faint, false, area.w - 4);
    } else if (popup_ == Popup::promotion) {
        Area area = popupFrame(44, 5, "Turn the pawn into a");
        int x = area.x + 2;
        for (size_t i = 0; i < promotions_.size(); i++) {
            static const char* const names[] = {"Queen", "Rook", "Bishop", "Knight"};
            x = button(x, area.y + 2, names[std::string("qrbn").find(promotionLetter(promotions_[i]))],
                    i == picked_,
                    [this, i] {
                        popup_ = Popup::none;
                        makeMove(Move(promotions_[i]));
                    }) +
                1;
        }
    }
}

void App::drawMessage() {
    if (message_.empty() || Clock::now() >= messageEnd_) {
        return;
    }
    int width = std::min(screen_.width() - 2, Screen::columns(message_) + 4);
    Area area = {screen_.width() - width - 1, screen_.height() - 2, width, 1};
    Color color = messageIsError_ ? theme().red : theme().accent;
    screen_.fill(area, theme().card);
    screen_.write(area.x, area.y, "▌", color);
    screen_.write(area.x + 2, area.y, message_, theme().text, false, width - 3);
}

void App::draw() {
    buttons_.clear();
    screen_.startFrame();
    int width = screen_.width(), height = screen_.height();
    screen_.fill({0, 0, width, height}, theme().stage);
    if (width < 40 || height < 15) {
        screen_.write(0, 0, "Please make the window larger", theme().text, true);
        return;
    }
    drawTop();
    drawBottom();
    Area middle = {0, 1, width, height - 2};
    if (sidebar_ && width >= 60) {
        // a second sidebar only when the board stays as large as without it
        bool twoSides =
            squareSize(width - 64, middle.h).h == squareSize(width - 30, middle.h).h && width >= 120;
        Area left = {0, middle.y, 30, middle.h};
        screen_.fill(left, theme().side);
        Area right = {width - 34, middle.y, 34, middle.h};
        if (twoSides) {
            screen_.fill(right, theme().side);
            drawMoves({left.x, left.y + 1, left.w, left.h - 2});
            drawEngine({right.x + 1, right.y + 1, right.w - 2, 8});
            drawGraph({right.x + 1, right.y + 10, right.w - 2, 6});
            middle.w -= right.w;
        } else {
            int engine = std::min(7, middle.h / 3), graph = middle.h >= 24 ? 5 : 0;
            drawMoves({left.x, left.y, left.w, left.h - engine - graph - 1});
            drawEngine({left.x, left.bottom() - engine - graph, left.w, engine});
            if (graph) {
                drawGraph({left.x, left.bottom() - graph, left.w, graph});
            }
        }
        middle.x += left.w;
        middle.w -= left.w;
    }
    drawBoard(middle);
    drawMessage();
    if (popup_ != Popup::none) {
        drawPopup();
    }
}

}  // namespace tempo::tui
