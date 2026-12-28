#pragma once

#include <optional>
#include <vector>

#include <QMetaType>
#include <QString>

#include "core/move.hpp"
#include "engine/option.hpp"
#include "gui/game_review.hpp"
#include "match/adjudication.hpp"
#include "match/game.hpp"
#include "tournament/tournament.hpp"

namespace tempo::gui {

struct GameStartRequest {
    /// From GameWorker::beginNextGame().
    quint64 id = 0;
    tempo::match::PlayerSpec white;
    tempo::match::PlayerSpec black;
    tempo::match::TimeControl timeControl;
    tempo::match::StartPosition startPosition;
    tempo::match::AdjudicationConfig adjudication;
};

struct GameStateUpdate {
    quint64 gameId = 0;
    tempo::match::GameSnapshot snapshot;
    std::vector<tempo::core::Move> legalMoves;
    bool interactive = false;
    bool engineTurn = false;
    bool canTakeBack = false;
};

struct AnalysisStartRequest {
    tempo::engine::EngineDefinition engine;
    int multiPv = 3;
};

struct TournamentStartRequest {
    /// From TournamentWorker::beginNext().
    quint64 id = 0;
    tempo::tournament::TournamentConfig config;
};

struct AnalysisPositionRequest {
    /// From AnalysisWorker::beginNextSearch().
    quint64 id = 0;
    tempo::core::Board board;
    std::vector<tempo::core::Move> history;
};

/// A position outside the game that a review looks at too, and the moves that lead to it.
struct VariationToReview {
    int node = 0;
    tempo::core::Board board;
    std::vector<tempo::core::Move> moves;
};

struct ReviewRequest {
    /// From ReviewWorker::beginNext().
    quint64 id = 0;
    tempo::engine::EngineDefinition engine;
    /// The game, with nothing checked yet.
    GameReview review;
    /// Moves that were played before the start position.
    std::vector<tempo::core::Move> startHistory;
    std::vector<VariationToReview> variations;
    /// For each position. Counting positions gives the same answer each time, also when the computer is busy.
    int nodes = 250'000;
    /// Slow engines don't have to look at all of them.
    int moveTimeMs = 1'000;
};

struct EngineOutputLine {
    /// The game or the search that it belongs to, so that late lines can be told apart.
    quint64 searchId = 0;
    QString source;
    int multiPv = 1;
    QString depth;
    /// Always from White's side, whoever is to move.
    QString score;
    std::optional<tempo::engine::SearchScore> whiteScore;
    std::optional<quint64> nodes;
    std::optional<quint64> nps;
    std::optional<int> hashfull;
    QString pvSan;
    std::vector<tempo::core::Move> pv;
    bool analysis = false;
};

struct EngineProbeResult {
    bool success = false;
    QString error;
    tempo::engine::EngineDefinition definition;
};

inline void registerGuiMetaTypes() {
    qRegisterMetaType<tempo::core::Move>("tempo::core::Move");
    qRegisterMetaType<tempo::core::Color>("tempo::core::Color");
    qRegisterMetaType<tempo::gui::GameStartRequest>("tempo::gui::GameStartRequest");
    qRegisterMetaType<tempo::gui::GameStateUpdate>("tempo::gui::GameStateUpdate");
    qRegisterMetaType<tempo::gui::AnalysisStartRequest>("tempo::gui::AnalysisStartRequest");
    qRegisterMetaType<tempo::gui::TournamentStartRequest>("tempo::gui::TournamentStartRequest");
    qRegisterMetaType<tempo::gui::AnalysisPositionRequest>("tempo::gui::AnalysisPositionRequest");
    qRegisterMetaType<tempo::gui::ReviewRequest>("tempo::gui::ReviewRequest");
    qRegisterMetaType<tempo::gui::ReviewedPosition>("tempo::gui::ReviewedPosition");
    qRegisterMetaType<tempo::gui::EngineOutputLine>("tempo::gui::EngineOutputLine");
    qRegisterMetaType<tempo::gui::EngineProbeResult>("tempo::gui::EngineProbeResult");
    qRegisterMetaType<tempo::tournament::TournamentSnapshot>("tempo::tournament::TournamentSnapshot");
    qRegisterMetaType<tempo::tournament::LiveGame>("tempo::tournament::LiveGame");
}

}  // namespace tempo::gui

Q_DECLARE_METATYPE(tempo::core::Move)
Q_DECLARE_METATYPE(tempo::core::Color)
Q_DECLARE_METATYPE(tempo::gui::GameStartRequest)
Q_DECLARE_METATYPE(tempo::gui::GameStateUpdate)
Q_DECLARE_METATYPE(tempo::gui::AnalysisStartRequest)
Q_DECLARE_METATYPE(tempo::gui::TournamentStartRequest)
Q_DECLARE_METATYPE(tempo::gui::AnalysisPositionRequest)
Q_DECLARE_METATYPE(tempo::gui::ReviewRequest)
Q_DECLARE_METATYPE(tempo::gui::ReviewedPosition)
Q_DECLARE_METATYPE(tempo::gui::EngineOutputLine)
Q_DECLARE_METATYPE(tempo::gui::EngineProbeResult)
Q_DECLARE_METATYPE(tempo::tournament::TournamentSnapshot)
Q_DECLARE_METATYPE(tempo::tournament::LiveGame)
