#include <unistd.h>

#include <iostream>
#include <string>

#include <QCoreApplication>

#include "tui/app.hpp"
#include "tui/engine_choice.hpp"

namespace {

constexpr const char* kHelp =
    "Tempo in the terminal: play against a chess engine, analyse and review games.\n"
    "\n"
    "  tempo_tui [--engine PATH] [GAME.pgn]\n"
    "\n"
    "  --engine PATH   use this UCI engine now, without adding it to the list\n"
    "  --help          show this text\n"
    "\n"
    "Press ? in the app for its keys, and e to choose or add an engine.\n";

int fail(const std::string& message) {
    std::cerr << "tempo_tui: " << message << "\n";
    return 1;
}

}  // namespace

int main(int argc, char** argv) {
    QCoreApplication application(argc, argv);  // Qt runs the engine and finds the settings
    std::string enginePath;
    std::string gamePath;
    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index];
        if (argument == "--help" || argument == "-h") {
            std::cout << kHelp;
            return 0;
        }
        if (argument == "--engine") {
            if (++index == argc) {
                return fail("--engine needs the path of an engine");
            }
            enginePath = argv[index];
        } else if (argument.size() > 1 && argument.front() == '-') {
            return fail("unknown option " + argument + ", see tempo_tui --help");
        } else if (gamePath.empty()) {
            gamePath = argument;
        } else {
            return fail("only one game can be opened");
        }
    }
    if (isatty(STDIN_FILENO) == 0 || isatty(STDOUT_FILENO) == 0) {
        return fail("this full screen app needs a terminal");
    }

    tempo::tui::App app;
    if (!enginePath.empty()) {
        const auto engine = tempo::tui::EngineChoice::fromPath(enginePath);
        if (!engine.hasValue()) {
            return fail(engine.error());
        }
        app.useEngine(engine.value());
    }
    std::string problem;
    if (!gamePath.empty() && !app.openFile(gamePath, &problem)) {
        return fail(gamePath + ": " + problem);
    }
    return app.run();
}
