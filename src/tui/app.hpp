// The full screen chess app: its state, and what keys, mouse and engine do to it.
// app.cpp holds the behavior and app_draw.cpp the look.
#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "core/board.hpp"
#include "core/move.hpp"
#include "core/types.hpp"
#include "engine/engine.hpp"
#include "tui/engine_choice.hpp"
#include "tui/engine_session.hpp"
#include "tui/evaluation.hpp"
#include "tui/game_record.hpp"
#include "tui/terminal.hpp"
#include "tui/theme.hpp"

namespace tempo::tui {

using Clock = std::chrono::steady_clock;
using tempo::core::Move;
using tempo::core::Square;

// Pieces are letters as in a FEN: "K" is White's king, "k" Black's, and 0 is an empty square
inline char pieceOn(const tempo::core::Board& position, Square square) {
    const tempo::core::Piece& piece = position.pieceAt(square);
    return piece.isNone() ? '\0' : tempo::core::pieceToFenChar(piece);
}

inline bool isWhite(char piece) {
    return piece >= 'A' && piece <= 'Z';
}

inline bool whiteToMove(const tempo::core::Board& position) {
    return position.sideToMove() == tempo::core::Color::White;
}

inline char promotionLetter(const Move& move) {
    return tempo::core::pieceToFenChar({move.promotion, tempo::core::Color::Black});
}

enum class Human { white, black, both };

// Everything that "undo" brings back
struct State {
    GameRecord game;
    int view = 0;  // the board shows the position after this many moves
    Human human = Human::white;
    std::vector<Score> scores{1};               // for each position
    std::vector<std::optional<Move>> bests{1};  // the engine's move in each position, from a review
    std::vector<std::string> marks;             // for each move: "?!", "?" or "??"
    bool unsaved = false;
};

class App {
public:
    App();

    void useEngine(const tempo::engine::EngineDefinition& engine);

    bool openFile(const std::string& path, std::string* error);
    int run();

private:
    enum class Tab { play, analysis };
    enum class Popup { none, palette, engines, help, newGame, input, promotion };
    enum class Input { move, position, open, save, engine };
    enum class Job { none, reply, analyse, hint, review };

    struct Command {
        std::string name, keyName;
        std::vector<uint32_t> keys;
        bool ctrl;
        std::function<void()> run;
        const char* hint = nullptr;  // short name in the bottom bar, if it is shown there
    };
    struct Button {
        Area area;
        std::function<void()> run;
    };

    // state changes
    void checkpoint();
    void replaceGame(const GameRecord& game, Human human);
    void makeMove(const Move& move);
    void trySquare(Square square);
    void undo();
    void goTo(int ply);
    void setTab(Tab tab);
    void startReview();
    void changeLevel(int by);
    void resign();
    void askQuit();
    void openEngines();
    void pickEngine(size_t index);
    void say(const std::string& text, bool error = false, double seconds = 4);
    bool humansTurn() const;
    bool computerPlays() const { return state_.human != Human::both; }

    // engine
    void directEngine();
    void engineNews();
    void engineFinished(const Move& best);

    // input
    void makeCommands();
    void runCommand(size_t index);
    void handle(const Event& event);
    void handleKey(const Event& event);
    void handlePopupKey(const Event& event);
    void openInput(Input kind);
    void submitInput();
    void openNewGame();
    void startNewGame();
    void changeNewGameRow(int by);
    std::vector<size_t> foundCommands() const;

    // drawing
    void draw();
    void drawTop();
    void drawBottom();
    Area squareSize(int width, int height) const;
    void drawTile(Area cell, char piece);
    void drawBoard(Area area);
    void drawPlayer(int x, int y, int width, bool white);
    void drawMoves(Area area);
    void drawEngine(Area area);
    void drawGraph(Area area);
    void drawPopup();
    void drawMessage();
    Area popupFrame(int width, int height, const std::string& title);
    void drawField(Area area, const std::string& text);
    int button(int x, int y, const std::string& label, bool strong, std::function<void()> run);
    bool hovered(Area area) const { return area.has(mouseX_, mouseY_); }
    std::string status() const;
    Score shownScore() const;
    const Theme& theme() const { return kThemes[theme_]; }

    EngineSession engine_;
    EngineChoice choice_;
    std::string engineName_ = "Engine";
    Screen screen_;
    State state_;
    std::vector<State> history_;
    std::vector<Command> commands_;
    std::vector<Button> buttons_;
    size_t theme_ = 0;
    bool running_ = true;

    Tab tab_ = Tab::play;
    size_t level_ = kDefaultLevel;
    bool flipped_ = false;
    bool sidebar_ = true;
    bool pictures_ = true;  // wanted, if the terminal can show them
    bool picturesPossible_ = false;
    bool picturesTurnedOff_ = false;  // by a setting of the terminal
    Square cursor_ = Square::E2;
    bool cursorShown_ = false;
    Square selected_ = Square::None;
    int mouseX_ = -1, mouseY_ = -1;

    Job job_ = Job::none;
    int jobPly_ = 0;
    tempo::engine::SearchLimits jobLimits_;
    tempo::engine::SearchInfo info_;
    int infoPly_ = -1;
    bool engineFailed_ = false;
    bool hintWanted_ = false;
    std::optional<Move> hint_;
    int reviewPly_ = -1;

    Popup popup_ = Popup::none;
    Input input_ = Input::move;
    std::string typed_, inputError_;
    bool overwrite_ = false;
    size_t picked_ = 0;
    std::vector<Move> promotions_;
    std::vector<tempo::engine::EngineDefinition> engines_;  // as shown by the engine list
    int newSide_ = 0, newStart_ = 0;

    std::string message_;
    bool messageIsError_ = false;
    Clock::time_point messageEnd_;
    bool quitAsked_ = false;
    int spinner_ = 0;
};

}  // namespace tempo::tui
