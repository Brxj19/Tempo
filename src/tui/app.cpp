#include "tui/app.hpp"

#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iterator>
#include <random>
#include <sstream>
#include <utility>

namespace tempo::tui {

namespace {

using tempo::core::Board;
using tempo::core::FenError;
using tempo::core::Move;
using tempo::core::makeSquare;
using tempo::core::Square;

const char* const kPicturesAdvice =
    "For smooth pieces, turn on terminal.integrated.enableImages in VS Code and open a new terminal.";

const char* describe(FenError error) {
    switch (error) {
    case FenError::InvalidFieldCount:
        return "A FEN has six parts with spaces between them";
    case FenError::InvalidBoard:
        return "The first part must describe eight rows of eight squares";
    case FenError::InvalidSideToMove:
        return "The second part must be w or b";
    case FenError::InvalidCastling:
        return "The castling part doesn't fit the position";
    case FenError::InvalidEnPassant:
        return "The en passant square doesn't fit the position";
    case FenError::InvalidHalfmoveClock:
    case FenError::InvalidFullmoveNumber:
        return "The last two parts must be numbers";
    case FenError::InvalidKings:
        return "Each side needs exactly one king";
    case FenError::InvalidPosition:
        break;
    }
    return "This position can't happen in a game";
}

}  // namespace

// ---------------------------------------------------------------- state changes

void App::say(const std::string& text, bool error, double seconds) {
    message_ = text;
    messageIsError_ = error;
    messageEnd_ = Clock::now() + std::chrono::milliseconds(static_cast<int>(seconds * 1000));
}

void App::checkpoint() {
    history_.push_back(state_);
    if (history_.size() > 500) {
        history_.erase(history_.begin());
    }
    selected_ = Square::None;
    hint_.reset();
    hintWanted_ = false;
    reviewPly_ = -1;
    infoPly_ = -1;
    jobPly_ = -1;  // whatever the engine is doing now is about the old game
}

void App::replaceGame(const GameRecord& game, Human human) {
    checkpoint();
    state_ = State();
    state_.game = game;
    state_.human = human;
    state_.scores.resize(static_cast<size_t>(game.length()) + 1);
    state_.bests.resize(static_cast<size_t>(game.length()) + 1);
    state_.marks.resize(static_cast<size_t>(game.length()));
    engineFailed_ = false;
    engine_.newGame();
}

bool App::openFile(const std::string& path, std::string* error) {
    std::ifstream file(path, std::ios::binary);
    std::ostringstream text;
    if (!file || !(text << file.rdbuf())) {
        *error = "can't read " + path;
        return false;
    }
    auto game = GameRecord::fromPgn(text.str());
    if (!game.hasValue()) {
        *error = game.error();
        return false;
    }
    replaceGame(game.value(), Human::both);
    tab_ = Tab::analysis;
    flipped_ = false;
    return true;
}

bool App::humansTurn() const {
    const Board& position = state_.game.at(state_.view);
    if (!state_.game.ending(state_.view).empty()) {
        return false;
    }
    if (tab_ == Tab::analysis) {
        return true;
    }
    return state_.view == state_.game.length() &&
           (state_.human == Human::both || (state_.human == Human::white) == whiteToMove(position));
}

void App::makeMove(const Move& move) {
    // the same move again only steps forward in the game
    if (state_.view < state_.game.length() && state_.game.move(state_.view) == move) {
        goTo(state_.view + 1);
        return;
    }
    checkpoint();
    if (state_.view < state_.game.length()) {
        say("The later moves were replaced. Press u to get them back.");
    }
    size_t length = static_cast<size_t>(state_.view);
    state_.game.truncate(state_.view);
    state_.game.play(move);
    state_.view++;
    state_.unsaved = true;
    state_.marks.resize(length);
    state_.marks.emplace_back();
    state_.scores.resize(length + 1);
    state_.scores.push_back(scoreOfEnding(state_.game, state_.view));
    state_.bests.resize(length + 1);
    state_.bests.emplace_back();
}

void App::trySquare(Square square) {
    const Board& position = state_.game.at(state_.view);
    if (!humansTurn()) {
        if (tab_ == Tab::play && state_.view < state_.game.length()) {
            say("This is an earlier position. Press End to go back to the game.");
        }
        return;
    }
    const char piece = pieceOn(position, square);
    if (piece && isWhite(piece) == whiteToMove(position)) {
        selected_ = selected_ == square ? Square::None : square;
        return;
    }
    if (selected_ == Square::None) {
        return;
    }
    std::vector<Move> fitting;
    for (const Move& move : position.legalMoves()) {
        if (move.from == selected_ && move.to == square) {
            fitting.push_back(move);
        }
    }
    if (fitting.empty()) {
        selected_ = Square::None;
        return;
    }
    if (fitting.size() == 1) {
        return makeMove(fitting[0]);
    }
    promotions_ = fitting;
    popup_ = Popup::promotion;
    picked_ = 0;
}

void App::undo() {
    if (history_.empty()) {
        return say("There is nothing to undo.");
    }
    bool newGame = state_.game.length() == 0;
    do {
        bool sameGame = state_.game.length() > 0;
        state_ = history_.back();
        history_.pop_back();
        if (!sameGame || state_.game.length() == 0) {
            break;
        }
        // against the computer, take back its move and yours
    } while (
        tab_ == Tab::play && !history_.empty() && !humansTurn() && state_.game.ending(state_.view).empty());
    if (newGame) {
        say("The game before is back.");
    }
    selected_ = Square::None;
    hint_.reset();
    hintWanted_ = false;
    reviewPly_ = -1;
    infoPly_ = -1;
    jobPly_ = -1;
}

void App::goTo(int ply) {
    ply = std::clamp(ply, 0, state_.game.length());
    if (ply == state_.view) {
        return;
    }
    state_.view = ply;
    selected_ = Square::None;
    hint_.reset();
    hintWanted_ = false;
}

void App::setTab(Tab tab) {
    tab_ = tab;
    selected_ = Square::None;
    engineFailed_ = false;
    if (tab == Tab::play) {
        state_.view = state_.game.length();
    }
}

void App::startReview() {
    if (state_.game.length() == 0) {
        return say("There are no moves to review yet.");
    }
    engineFailed_ = false;
    reviewPly_ = 0;
    jobPly_ = -1;
}

void App::changeLevel(int by) {
    level_ = static_cast<size_t>(
        std::clamp(static_cast<int>(level_) + by, 0, static_cast<int>(kLevels.size()) - 1));
    say(std::string("Level ") + kLevels[level_].name);
}

void App::resign() {
    if (tab_ != Tab::play || !computerPlays() || !state_.game.ending(state_.game.length()).empty()) {
        return say("You can resign only in a running game against the computer.");
    }
    checkpoint();
    state_.game.resultOverride = state_.human == Human::white ? "0-1" : "1-0";
    state_.view = state_.game.length();
}

void App::askQuit() {
    if (!state_.unsaved || quitAsked_) {
        running_ = false;
        return;
    }
    quitAsked_ = true;
    say("This game is not saved. Press q again to quit, or s to save it.");
}

// ---------------------------------------------------------------- engine

App::App() {
    makeCommands();
    if (const auto engine = choice_.preferred()) {
        useEngine(*engine);
    }
    if (!choice_.listProblem().empty()) {
        say(choice_.listProblem(), true, 10);
    }
}

void App::useEngine(const tempo::engine::EngineDefinition& engine) {
    const std::string name = engineTitle(engine);
    // the game goes on against the new engine
    if (computerPlays()) {
        for (std::string* player : {&state_.game.white, &state_.game.black}) {
            if (*player == engineName_) {
                *player = name;
            }
        }
    }
    engineName_ = name;
    engine_.setEngine(engine);
    engineFailed_ = false;
    jobPly_ = -1;
}

void App::openEngines() {
    popup_ = Popup::engines;
    engines_ = choice_.engines();
    picked_ = 0;
    for (size_t i = 0; i < engines_.size(); i++) {
        if (engineTitle(engines_[i]) == engineName_) {
            picked_ = i;
        }
    }
}

// The row after the last engine adds one
void App::pickEngine(size_t index) {
    popup_ = Popup::none;
    if (index >= engines_.size()) {
        return openInput(Input::engine);
    }
    useEngine(engines_[index]);
    choice_.remember(engines_[index]);
    say("Engine: " + engineName_);
}

// Compares what the engine should be doing with what it does
void App::directEngine() {
    Job job = Job::none;
    int ply = state_.view;
    tempo::engine::SearchLimits limits;
    const GameRecord& game = state_.game;

    // positions without a move need no search in a review
    while (reviewPly_ >= 0) {
        size_t index = static_cast<size_t>(reviewPly_);
        Score ending = scoreOfEnding(game, reviewPly_);
        if (!ending.known && !game.at(reviewPly_).legalMoves().empty()) {
            break;
        }
        state_.scores[index] = ending;
        state_.bests[index].reset();
        if (index > 0) {
            state_.marks[index - 1] = moveMark(state_.scores[index - 1], ending,
                whiteToMove(game.at(reviewPly_ - 1)), state_.bests[index - 1] == game.move(reviewPly_ - 1));
        }
        reviewPly_ = reviewPly_ < game.length() ? reviewPly_ + 1 : -1;
        if (reviewPly_ < 0) {
            say("The review is done. Marked moves show what was better.");
        }
    }

    if (reviewPly_ >= 0) {
        job = Job::review;
        ply = reviewPly_;
        limits.moveTimeMs = 250;
    } else if (hintWanted_ && game.ending(ply).empty()) {
        job = Job::hint;
        limits.moveTimeMs = 1000;
    } else if (tab_ == Tab::analysis && game.at(ply).legalMoves().size() > 0) {
        job = Job::analyse;
        limits.infinite = true;
    } else if (tab_ == Tab::play && computerPlays() && game.ending(game.length()).empty() &&
               whiteToMove(game.last()) != (state_.human == Human::white)) {
        job = Job::reply;
        ply = game.length();
        limits = kLevels[level_].limits();
    }
    if (engineFailed_) {
        job = Job::none;
        reviewPly_ = -1;
        hintWanted_ = false;
    }

    if (job == job_ && (job == Job::none || (ply == jobPly_ && limits.depth == jobLimits_.depth &&
                                                limits.moveTimeMs == jobLimits_.moveTimeMs))) {
        return;
    }
    engine_.cancel();
    job_ = job;
    jobPly_ = ply;
    jobLimits_ = limits;
    if (job == Job::none) {
        return;
    }

    info_ = tempo::engine::SearchInfo();
    infoPly_ = ply;
    engine_.search(game.at(ply), game.movesUntil(ply), limits);
}

void App::engineNews() {
    EngineSession::News news = engine_.takeNews();
    if (job_ == Job::none) {
        return;
    }
    if (news.info) {
        // a line without moves doesn't make the last one wrong
        if (news.info->pv.empty()) {
            news.info->pv = info_.pv;
        }
        info_ = std::move(*news.info);
        state_.scores[static_cast<size_t>(jobPly_)] =
            scoreFromEngine(*info_.score, state_.game.at(jobPly_).sideToMove());
    }
    if (news.bestMove) {
        return engineFinished(*news.bestMove);
    }
    if (news.problem.empty()) {
        return;
    }
    engineFailed_ = true;
    say(news.problem + " Press e to choose an engine, or 1 to try again.", true, 10);
}

void App::engineFinished(const Move& best) {
    const Job job = job_;
    if (job == Job::analyse) {
        return;  // it searched as deep as it can, so asking the same again is no use
    }
    job_ = Job::none;
    if (job == Job::hint) {
        hintWanted_ = false;
        hint_ = best;
    } else if (job == Job::reply) {
        bool follow = state_.view == state_.game.length();
        int view = state_.view;
        const tempo::engine::SearchInfo info = info_;
        state_.view = state_.game.length();
        makeMove(best);
        if (!follow) {
            state_.view = view;
        }
        info_ = info;
        infoPly_ = state_.game.length() - 1;
    } else if (job == Job::review && reviewPly_ >= 0) {
        size_t index = static_cast<size_t>(reviewPly_);
        state_.bests[index] = best;
        if (index > 0) {
            state_.marks[index - 1] = moveMark(state_.scores[index - 1], state_.scores[index],
                whiteToMove(state_.game.at(reviewPly_ - 1)),
                state_.bests[index - 1] == state_.game.move(reviewPly_ - 1));
        }
        if (reviewPly_ < state_.game.length()) {
            reviewPly_++;
        } else {
            reviewPly_ = -1;
            say("The review is done. Marked moves show what was better.");
        }
    }
}

// ---------------------------------------------------------------- input

void App::makeCommands() {
    auto add = [&](const std::string& name, const std::string& keyName, std::vector<uint32_t> keys,
                   std::function<void()> run, const char* hint = nullptr, bool ctrl = false) {
        commands_.push_back({name, keyName, std::move(keys), ctrl, std::move(run), hint});
    };

    add("New game", "n", {'n'}, [this] { openNewGame(); }, "New");
    add("Type a move", "m", {'m'}, [this] { openInput(Input::move); }, "Move");
    add("Undo", "u", {'u'}, [this] { undo(); }, "Undo");
    add(
        "Show a hint", "h", {'h'},
        [this] {
            if (!humansTurn()) {
                return say("A hint is there for your own move.");
            }
            engineFailed_ = false;
            hintWanted_ = true;
        },
        "Hint");
    add("Review the game and mark mistakes", "v", {'v'}, [this] { startReview(); }, "Review");
    add("Turn the board around", "f", {'f'}, [this] { flipped_ = !flipped_; }, "Flip");
    add("Previous move", "[", {'[', ','}, [this] { goTo(state_.view - 1); });
    add("Next move", "]", {']', '.'}, [this] { goTo(state_.view + 1); });
    add("Go to the start", "Home", {keyHome}, [this] { goTo(0); });
    add("Go to the last move", "End", {keyEnd}, [this] { goTo(state_.game.length()); });
    add("Play", "1", {'1'}, [this] { setTab(Tab::play); });
    add("Analyse", "2", {'2'}, [this] { setTab(Tab::analysis); });
    add("Switch between play and analysis", "Tab", {keyTab, keyBackTab},
        [this] { setTab(tab_ == Tab::play ? Tab::analysis : Tab::play); });
    add("Stronger computer", "+", {'+', '='}, [this] { changeLevel(1); });
    add("Weaker computer", "-", {'-'}, [this] { changeLevel(-1); });
    add("Choose an engine", "e", {'e'}, [this] { openEngines(); }, "Engine");
    add("Resign", "R", {'R'}, [this] { resign(); });
    add("Save the game (PGN)", "s", {'s'}, [this] { openInput(Input::save); }, "Save");
    add("Open a game (PGN)", "o", {'o'}, [this] { openInput(Input::open); }, "Open");
    add("Set up a position (FEN)", "p", {'p'}, [this] { openInput(Input::position); });
    add("Show the position as FEN", "F", {'F'},
        [this] { say(state_.game.at(state_.view).toFen(), false, 20); });
    add("Next color theme", "t", {'t'}, [this] {
        theme_ = (theme_ + 1) % (std::size(kThemes));
        say(std::string("Theme: ") + theme().name);
    });
    add("Pieces as pictures or characters", "b", {'b'}, [this] {
        if (picturesTurnedOff_) {
            return say(kPicturesAdvice, false, 12);
        }
        if (!picturesPossible_) {
            return say("This terminal can't show pictures. iTerm2, Ghostty, kitty, WezTerm and VS Code can.",
                false, 8);
        }
        pictures_ = !pictures_;
    });
    add("Show or hide the sidebar", "Ctrl+B", {'b'}, [this] { sidebar_ = !sidebar_; }, nullptr, true);
    add(
        "All commands", "Ctrl+P", {'p'},
        [this] {
            popup_ = Popup::palette;
            typed_.clear();
            picked_ = 0;
        },
        "Commands", true);
    add("Help", "?", {'?'}, [this] { popup_ = Popup::help; }, "Help");
    add("Quit", "q", {'q'}, [this] { askQuit(); }, "Quit");
}

void App::runCommand(size_t index) {
    popup_ = Popup::none;
    commands_[index].run();
}

std::vector<size_t> App::foundCommands() const {
    auto lowered = [](std::string text) {
        for (char& c : text) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        return text;
    };
    std::string wanted = lowered(typed_);
    std::vector<size_t> starts, contains;
    for (size_t i = 0; i < commands_.size(); i++) {
        size_t at = lowered(commands_[i].name).find(wanted);
        if (at == 0) {
            starts.push_back(i);
        } else if (at != std::string::npos) {
            contains.push_back(i);
        }
    }
    starts.insert(starts.end(), contains.begin(), contains.end());
    return starts;
}

void App::openInput(Input kind) {
    if (kind == Input::move && !humansTurn()) {
        return say(state_.game.ending(state_.view).empty() ? "It is not your move."
                                                           : "The game is over. Press n for a new one.");
    }
    popup_ = Popup::input;
    input_ = kind;
    typed_.clear();
    inputError_.clear();
    overwrite_ = false;
    if (kind == Input::save) {
        char name[64];
        std::time_t now = std::time(nullptr);
        std::strftime(name, sizeof(name), "tempo-%Y-%m-%d-%H%M.pgn", std::localtime(&now));
        typed_ = name;
    }
}

void App::submitInput() {
    while (!typed_.empty() && typed_.back() == ' ') {
        typed_.pop_back();
    }
    if (typed_.empty()) {
        popup_ = Popup::none;
        return;
    }
    std::string path = typed_;
    const char* home = std::getenv("HOME");
    if (home && path.rfind("~/", 0) == 0) {
        path = home + path.substr(1);
    }

    if (input_ == Input::move) {
        auto move = humansTurn() ? parseTypedMove(state_.game.at(state_.view), typed_) : std::nullopt;
        if (!move) {
            inputError_ = "That is not a legal move here";
            return;
        }
        popup_ = Popup::none;
        makeMove(*move);
    } else if (input_ == Input::position) {
        const auto position = Board::fromFen(typed_);
        if (!position.hasValue()) {
            inputError_ = describe(position.error());
            return;
        }
        popup_ = Popup::none;
        replaceGame(GameRecord(position.value()), Human::both);
        tab_ = Tab::analysis;
        say("To play from here, press n and choose \"this position\".");
    } else if (input_ == Input::open) {
        if (!openFile(path, &inputError_)) {
            return;
        }
        popup_ = Popup::none;
        say("Opened " + typed_ + ". Press v to find the mistakes.");
    } else if (input_ == Input::engine) {
        const auto engine = choice_.add(path);
        if (!engine.hasValue()) {
            inputError_ = engine.error();
            return;
        }
        popup_ = Popup::none;
        useEngine(engine.value());
        choice_.remember(engine.value());
        say("Engine: " + engineName_);
    } else {
        if (access(path.c_str(), F_OK) == 0 && !overwrite_) {
            overwrite_ = true;
            inputError_ = "This file exists. Press Enter again to replace it";
            return;
        }
        std::ofstream file(path);
        file << state_.game.toPgn();
        file.close();
        if (!file) {
            inputError_ = "This file can't be written";
            return;
        }
        popup_ = Popup::none;
        state_.unsaved = false;
        say("Saved to " + typed_);
    }
}

void App::openNewGame() {
    popup_ = Popup::newGame;
    picked_ = 0;
    newStart_ = 0;
}

void App::changeNewGameRow(int by) {
    if (picked_ == 0) {
        newSide_ = (newSide_ + by + 4) % 4;
    } else if (picked_ == 1) {
        level_ = static_cast<size_t>(
            std::clamp(static_cast<int>(level_) + by, 0, static_cast<int>(kLevels.size()) - 1));
    } else if (picked_ == 2) {
        newStart_ = 1 - newStart_;
    }
}

void App::startNewGame() {
    popup_ = Popup::none;
    GameRecord game = newStart_ ? GameRecord(state_.game.at(state_.view)) : GameRecord();
    bool white = newSide_ == 2 ? std::random_device{}() % 2 == 0 : newSide_ != 1;
    Human human = newSide_ == 3 ? Human::both : white ? Human::white : Human::black;
    if (human != Human::both) {
        game.white = white ? "You" : engineName_;
        game.black = white ? engineName_ : "You";
    }
    replaceGame(game, human);
    tab_ = Tab::play;
    flipped_ = human == Human::black;
    cursor_ = makeSquare(4, flipped_ ? 6 : 1);
}

void App::handle(const Event& event) {
    switch (event.kind) {
    case Event::hangUp:
        running_ = false;
        break;
    case Event::resize:       // run() asks for the size every time
    case Event::kittyImages:  // and for images
    case Event::abilities:
    case Event::cellSize:
        break;
    case Event::paste:
        if (popup_ == Popup::input || popup_ == Popup::palette) {
            for (char c : event.text) {
                if (static_cast<unsigned char>(c) >= 32 && c != 127) {
                    typed_ += c;
                }
            }
            overwrite_ = false;
            picked_ = 0;
        }
        break;
    case Event::move:
        mouseX_ = event.x;
        mouseY_ = event.y;
        break;
    case Event::wheel:
        if (popup_ == Popup::none) {
            goTo(state_.view + event.direction);
        } else if (popup_ == Popup::palette) {
            Event key;
            key.code = event.direction < 0 ? keyUp : keyDown;
            handlePopupKey(key);
        }
        break;
    case Event::click:
        mouseX_ = event.x;
        mouseY_ = event.y;
        cursorShown_ = false;
        // the last one drawn is on top
        for (size_t i = buttons_.size(); i-- > 0;) {
            if (buttons_[i].area.has(event.x, event.y)) {
                auto run = buttons_[i].run;  // drawing again would destroy it
                run();
                break;
            }
        }
        break;
    case Event::key:
        if (event.code != 'q') {
            quitAsked_ = false;
        }
        if (event.ctrl && event.code == 'c') {
            if (popup_ != Popup::none) {
                popup_ = Popup::none;
            } else {
                askQuit();
            }
        } else if (popup_ != Popup::none) {
            handlePopupKey(event);
        } else {
            handleKey(event);
        }
        break;
    }
}

void App::handleKey(const Event& event) {
    int files = 0, ranks = 0;
    switch (event.code) {
    case keyLeft:
        files = -1;
        break;
    case keyRight:
        files = 1;
        break;
    case keyUp:
        ranks = 1;
        break;
    case keyDown:
        ranks = -1;
        break;
    case keyPageUp:
        return goTo(state_.view - 10);
    case keyPageDown:
        return goTo(state_.view + 10);
    case keyEnter:
    case ' ':
        cursorShown_ = true;
        return trySquare(cursor_);
    case keyEscape:
        if (reviewPly_ >= 0) {
            say("The review was stopped.");
        }
        reviewPly_ = -1;
        selected_ = Square::None;
        hint_.reset();
        hintWanted_ = false;
        return;
    case '/':
        for (size_t i = 0; i < commands_.size(); i++) {
            if (commands_[i].name == "All commands") {
                return runCommand(i);
            }
        }
        return;
    default:
        break;
    }
    if (files || ranks) {
        // the first press only shows where the cursor is
        if (cursorShown_) {
            int turn = flipped_ ? -1 : 1;
            cursor_ = makeSquare(std::clamp(fileOf(cursor_) + files * turn, 0, 7),
                std::clamp(rankOf(cursor_) + ranks * turn, 0, 7));
        }
        cursorShown_ = true;
        return;
    }
    for (size_t i = 0; i < commands_.size(); i++) {
        for (uint32_t key : commands_[i].keys) {
            if (key == event.code && commands_[i].ctrl == event.ctrl) {
                return runCommand(i);
            }
        }
    }
}

void App::handlePopupKey(const Event& event) {
    if (event.code == keyEscape) {
        popup_ = Popup::none;
        return;
    }
    bool typing = popup_ == Popup::input || popup_ == Popup::palette;
    if (typing) {
        bool changed = true;
        if (event.code == keyBackspace) {
            while (!typed_.empty() && (typed_.back() & 0xC0) == 0x80) {
                typed_.pop_back();
            }
            if (!typed_.empty()) {
                typed_.pop_back();
            }
        } else if (event.ctrl && event.code == 'u') {
            typed_.clear();
        } else if (!event.ctrl && event.code >= 32 && event.code < 127) {
            typed_ += static_cast<char>(event.code);
        } else if (!event.ctrl && event.code >= 0xA0 && event.code < 0x800) {
            typed_ += static_cast<char>(0xC0 | (event.code >> 6));
            typed_ += static_cast<char>(0x80 | (event.code & 0x3F));
        } else {
            changed = false;
        }
        if (changed) {
            picked_ = 0;
            overwrite_ = false;
            inputError_.clear();
            return;
        }
    }

    size_t count = popup_ == Popup::palette     ? foundCommands().size()
                   : popup_ == Popup::newGame   ? 4
                   : popup_ == Popup::engines   ? engines_.size() + 1
                   : popup_ == Popup::promotion ? promotions_.size()
                                                : 0;
    bool back = event.code == keyUp || event.code == keyBackTab ||
                (popup_ == Popup::promotion && event.code == keyLeft);
    bool forward = event.code == keyDown || event.code == keyTab ||
                   (popup_ == Popup::promotion && event.code == keyRight);
    if (count && back) {
        picked_ = (picked_ + count - 1) % count;
    } else if (count && forward) {
        picked_ = (picked_ + 1) % count;
    } else if (popup_ == Popup::help) {
        popup_ = Popup::none;
    } else if (popup_ == Popup::newGame) {
        if (event.code == keyLeft || event.code == keyRight || event.code == ' ') {
            changeNewGameRow(event.code == keyLeft ? -1 : 1);
        } else if (event.code == keyEnter) {
            startNewGame();
        }
    } else if (popup_ == Popup::promotion) {
        for (size_t i = 0; i < promotions_.size(); i++) {
            if (event.code == static_cast<uint32_t>(promotionLetter(promotions_[i])) ||
                (event.code == keyEnter && i == picked_)) {
                popup_ = Popup::none;
                return makeMove(promotions_[i]);
            }
        }
    } else if (event.code == keyEnter && popup_ == Popup::engines) {
        pickEngine(picked_);
    } else if (event.code == keyEnter && popup_ == Popup::input) {
        submitInput();
    } else if (event.code == keyEnter && popup_ == Popup::palette) {
        auto found = foundCommands();
        if (!found.empty()) {
            runCommand(found[picked_]);
        }
    }
}

int App::run() {
    if (state_.game.white == "White" && state_.game.length() == 0) {
        state_.game.white = "You";
        state_.game.black = engineName_;
    }
    Terminal terminal;
    while (running_) {
        directEngine();
        int width, height;
        double cellWidth, cellHeight;
        terminal.size(&width, &height, &cellWidth, &cellHeight);
        picturesPossible_ = terminal.images() != Images::none;
        screen_.setImages(terminal.images(), cellWidth, cellHeight);
        if (terminal.imagesTurnedOff() && !picturesTurnedOff_) {
            picturesTurnedOff_ = true;
            say(kPicturesAdvice, false, 12);
        }
        if (width != screen_.width() || height != screen_.height()) {
            screen_.resize(width, height);
        }
        draw();
        screen_.show(STDOUT_FILENO, terminal.trueColor());

        // sleep until something happens; only a turning wheel or a message needs a clock
        int timeout = -1;
        if (job_ == Job::reply || job_ == Job::hint) {
            timeout = 150;
        }
        if (!message_.empty()) {
            auto left =
                std::chrono::duration_cast<std::chrono::milliseconds>(messageEnd_ - Clock::now()).count();
            if (left <= 0) {
                message_.clear();
            } else {
                timeout = timeout < 0 ? static_cast<int>(left) + 1
                                      : std::min<int>(timeout, static_cast<int>(left) + 1);
            }
        }
        bool engineReady = false;
        auto events = terminal.wait(timeout, engine_.newsFd(), &engineReady);
        spinner_ = static_cast<int>(
            std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count() /
            150 % 4);
        for (const Event& event : events) {
            handle(event);
        }
        // drop a search that the events made useless before reading about it
        directEngine();
        if (engineReady) {
            engineNews();
        }
    }
    return 0;
}

}  // namespace tempo::tui
