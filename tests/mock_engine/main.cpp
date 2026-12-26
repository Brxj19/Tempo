#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "core/board.hpp"
#include "core/notation.hpp"
#include "core/variant.hpp"

namespace {

std::vector<std::string> splitTokens(const std::string& line) {
    std::istringstream stream(line);
    std::vector<std::string> tokens;
    std::string token;
    while (stream >> token) {
        tokens.push_back(token);
    }
    return tokens;
}

bool usesDeterministicBoardMode(const std::string& mode) {
    return mode == "deterministic" || mode == "illegal_move" || mode == "interactive" ||
        mode == "thinks_until_stop";
}

tempo::core::Board parseUciPosition(const std::string& line) {
    const std::vector<std::string> tokens = splitTokens(line);
    tempo::core::Board board = tempo::core::standardRules().initialBoard();
    std::size_t index = 1;

    if (index < tokens.size() && tokens[index] == "startpos") {
        board = tempo::core::standardRules().initialBoard();
        ++index;
    } else if (index < tokens.size() && tokens[index] == "fen" && index + 6 < tokens.size()) {
        std::ostringstream fen;
        for (std::size_t field = 0; field < 6; ++field) {
            if (field > 0) {
                fen << ' ';
            }
            fen << tokens[index + 1 + field];
        }
        auto parsed = tempo::core::Board::fromFen(fen.str());
        if (parsed.hasValue()) {
            board = parsed.value();
        }
        index += 7;
    }

    if (index < tokens.size() && tokens[index] == "moves") {
        ++index;
        while (index < tokens.size()) {
            auto parsedMove = tempo::core::moveFromUci(tokens[index], board);
            if (parsedMove.hasValue()) {
                board.makeMove(parsedMove.value());
            }
            ++index;
        }
    }

    return board;
}

std::vector<tempo::core::Move> sortedMoves(const tempo::core::Board& board) {
    std::vector<tempo::core::Move> moves = board.legalMoves();
    std::sort(moves.begin(), moves.end(), [&](const tempo::core::Move& lhs, const tempo::core::Move& rhs) {
        return tempo::core::moveToUci(lhs, board) < tempo::core::moveToUci(rhs, board);
    });
    return moves;
}

// Sees a checkmate in one move and plays the first move in alphabetical order otherwise
std::string searchLikeAPlayer(const tempo::core::Board& board) {
    const std::vector<tempo::core::Move> moves = sortedMoves(board);
    if (moves.empty()) {
        return "0000";
    }
    tempo::core::Move best = moves.front();
    std::string score = "cp 12";
    for (const tempo::core::Move& move : moves) {
        const tempo::core::GameResult result = board.afterMove(move).result();
        if (result == tempo::core::GameResult::WhiteWinsCheckmate || result == tempo::core::GameResult::BlackWinsCheckmate) {
            best = move;
            score = "mate 1";
            break;
        }
    }
    const std::string uci = tempo::core::moveToUci(best, board);
    std::cout << "info depth 3 score " << score << " nodes 2048 nps 4096 time 5 pv " << uci << "\n";
    std::cout << "info depth 4 currmove " << uci << " currmovenumber 1\n";
    return uci;
}

void runUci(const std::string& mode) {
    tempo::core::Board board = tempo::core::standardRules().initialBoard();
    int multiPv = 1;
    std::string pendingBestMove;  // of a search that goes on until "stop"
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line == "uci") {
            std::cout << "id name Tempo Mock UCI\n";
            std::cout << "id author OpenAI\n";
            std::cout << "option name Hash type spin default 16 min 1 max 1024\n";
            std::cout << "option name MultiPV type spin default 1 min 1 max 4\n";
            std::cout << "option name UCI_Chess960 type check default false\n";
            if (mode == "garbage_handshake") {
                std::cout << "option name Broken type spin default abc min 1 max 2\n";
            } else if (mode != "no_uciok") {
                std::cout << "uciok\n";
            }
            std::cout.flush();
        } else if (line == "isready") {
            if (mode != "no_readyok") {
                std::cout << "readyok\n";
                std::cout.flush();
            }
        } else if (line.rfind("setoption name MultiPV value ", 0) == 0) {
            multiPv = std::max(1, std::atoi(line.substr(27).c_str()));
        } else if (line == "ucinewgame") {
            board = tempo::core::standardRules().initialBoard();
        } else if (line.rfind("position ", 0) == 0) {
            if (usesDeterministicBoardMode(mode)) {
                board = parseUciPosition(line);
            }
        } else if (line.rfind("go", 0) == 0) {
            if (mode == "crash_after_go") {
                std::exit(2);
            }
            if (mode == "ignore_stop") {
                std::cout << "info depth 5 score cp 23 nodes 1000 time 10 pv e2e4 e7e5\n";
                std::cout.flush();
            } else if (mode == "interactive" || mode == "thinks_until_stop") {
                pendingBestMove = searchLikeAPlayer(board);
                if (line.find("movetime") != std::string::npos) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                }
                if (mode == "interactive" && line.find("infinite") == std::string::npos) {
                    std::cout << "bestmove " << pendingBestMove << "\n";
                    pendingBestMove.clear();
                }
                std::cout.flush();
            } else if (mode == "garbage_search") {
                std::cout << "bestmove ???\n";
                std::cout.flush();
            } else if (usesDeterministicBoardMode(mode)) {
                if (mode == "illegal_move") {
                    std::cout << "info depth 6 score cp 250 nodes 2048 nps 4096 time 0 pv a1a1\n";
                    std::cout << "bestmove a1a1\n";
                    std::cout.flush();
                } else {
                    const auto moves = sortedMoves(board);
                    const tempo::core::Move bestMove = moves.front();
                    const std::string uci = tempo::core::moveToUci(bestMove, board);
                    const int score = static_cast<int>(board.moveHistory().size()) * 5 - 12;
                    const int lines = std::min<int>(multiPv, static_cast<int>(moves.size()));
                    for (int index = 0; index < lines; ++index) {
                        const std::string pvUci = tempo::core::moveToUci(moves[static_cast<std::size_t>(index)], board);
                        std::cout << "info multipv " << (index + 1)
                                  << " depth 6 score cp " << (score - index * 7)
                                  << " nodes " << (2048 + index * 256)
                                  << " nps " << (4096 + index * 128)
                                  << " time 0 pv " << pvUci << "\n";
                    }
                    std::cout << "bestmove " << uci << "\n";
                    std::cout.flush();
                }
            } else if (mode != "no_bestmove") {
                const int lines = std::max(1, multiPv);
                for (int index = 0; index < lines; ++index) {
                    std::cout << "info multipv " << (index + 1)
                              << " depth 5 seldepth 7 score cp " << (23 - index * 11)
                              << " nodes " << (1000 + index * 100)
                              << " nps " << (10000 + index * 500)
                              << " time 10 pv e2e4 e7e5\n";
                }
                std::cout << "bestmove e2e4 ponder e7e5\n";
                std::cout.flush();
            }
        } else if (line == "stop" && !pendingBestMove.empty()) {
            std::cout << "bestmove " << pendingBestMove << "\n";
            pendingBestMove.clear();
            std::cout.flush();
        } else if (line == "quit") {
            break;
        }
    }
}

struct CecpMock {
    std::string mode;
    tempo::core::Board board = tempo::core::standardRules().initialBoard();
    bool force = false;
    bool thinking = false;
    bool resigns = false;

    void say(const std::string& text) const {
        std::cout << text << std::endl;
    }

    void move() {
        thinking = false;
        const tempo::core::Move move = sortedMoves(board).front();
        const std::string text = tempo::core::moveToUci(move, board);
        say("  3   12   5   2048  " + std::to_string(board.fullmoveNumber()) + ". " + tempo::core::moveToSan(move, board));
        board.makeMove(move);
        say((mode == "old" ? "My move is: " : "move ") + text);
    }

    void think() {
        // Words that are not moves
        say("thinking about this position");
        if (resigns) {
            say("resign");
        } else if (mode == "thinks_until_stop") {
            thinking = true;
            say("1 100003 1 10 e2e4");
        } else {
            move();
        }
    }

    void userMove(const std::string& text) {
        const auto parsed = tempo::core::moveFromUci(text, board);
        if (!parsed.hasValue()) {
            say("Illegal move: " + text);
            return;
        }
        board.makeMove(parsed.value());
        if (!force) {
            think();
        }
    }

    void handle(const std::string& line) {
        const std::vector<std::string> tokens = splitTokens(line);
        const std::string& command = tokens.front();
        if (command == "protover" && mode != "old") {
            say("feature myname=\"Tempo Mock CECP\" ping=1 setboard=1");
            say("feature usermove=1 san=0 analyze=1 done=1");
        } else if (command == "new") {
            board = tempo::core::standardRules().initialBoard();
            force = false;
        } else if (command == "force") {
            force = true;
        } else if (command == "setboard") {
            board = tempo::core::Board::fromFen(line.substr(9)).value();
        } else if (command == "ping") {
            say("pong " + tokens.at(1));
        } else if (command == "usermove") {
            userMove(tokens.at(1));
        } else if (command == "go") {
            force = false;
            think();
        } else if (command == "analyze") {
            say("4 33 100 5000 d4 d5");
        } else if (command == "?" && thinking) {
            move();
        } else if (mode == "old" && tempo::core::moveFromUci(command, board).hasValue()) {
            userMove(command);
        }
    }
};

/// Keeps a real board, unlike the modes for a broken engine.
void runCecpPlayer(const std::string& mode) {
    CecpMock mock;
    mock.mode = mode;
    mock.resigns = mode == "resigns";
    std::string line;
    while (std::getline(std::cin, line) && line != "quit") {
        if (!splitTokens(line).empty()) {
            mock.handle(line);
        }
    }
}

void runCecp(const std::string& mode) {
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.rfind("protover 2", 0) == 0) {
            if (mode == "garbage_handshake") {
                std::cout << "feature myname=\"Broken done=1\n";
            } else if (mode == "no_done") {
                std::cout << "feature done=0\n";
            } else {
                std::cout << "feature myname=\"Tempo Mock CECP\" setboard=1 usermove=1 done=1\n";
            }
            std::cout.flush();
        } else if (line == "go") {
            if (mode == "crash_after_go") {
                std::exit(2);
            }
            if (mode == "garbage_search") {
                std::cout << "move ???\n";
                std::cout.flush();
            } else if (mode != "no_bestmove") {
                std::cout << "5 23 10 1000 e2e4 e7e5\n";
                std::cout << "move e2e4\n";
                std::cout.flush();
            }
        } else if (line == "quit") {
            break;
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
    const std::string protocol = argc > 1 ? argv[1] : "uci";
    const std::string mode = argc > 2 ? argv[2] : "normal";

    if (protocol == "cecp" && (mode == "plays" || mode == "old" || mode == "resigns" || mode == "thinks_until_stop")) {
        runCecpPlayer(mode);
    } else if (protocol == "cecp") {
        runCecp(mode);
    } else {
        runUci(mode);
    }
    return 0;
}
