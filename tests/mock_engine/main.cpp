#include <cstdlib>
#include <iostream>
#include <string>

namespace {

void runUci(const std::string& mode) {
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line == "uci") {
            std::cout << "id name Tempo Mock UCI\n";
            std::cout << "id author OpenAI\n";
            std::cout << "option name Hash type spin default 16 min 1 max 1024\n";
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
        } else if (line.rfind("go", 0) == 0) {
            if (mode == "crash_after_go") {
                std::exit(2);
            }
            if (mode == "garbage_search") {
                std::cout << "bestmove ???\n";
                std::cout.flush();
            } else if (mode != "no_bestmove") {
                std::cout << "info depth 5 seldepth 7 score cp 23 nodes 1000 nps 10000 time 10 pv e2e4 e7e5\n";
                std::cout << "bestmove e2e4 ponder e7e5\n";
                std::cout.flush();
            }
        } else if (line == "quit") {
            break;
        }
    }
}

void runCecp(const std::string& mode) {
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.rfind("protover 2", 0) == 0) {
            if (mode == "garbage_handshake") {
                std::cout << "feature myname=\"Broken done=1\n";
            } else if (mode != "no_done") {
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

    if (protocol == "cecp") {
        runCecp(mode);
    } else {
        runUci(mode);
    }
    return 0;
}
