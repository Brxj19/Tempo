#include "pgn/pgn.hpp"

#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>

#include "match/clock.hpp"
#include "core/variant.hpp"

namespace tempo::pgn {
namespace {

std::string todayDate() {
    const std::time_t now = std::time(nullptr);
    std::tm localTime{};
#if defined(_WIN32)
    localtime_s(&localTime, &now);
#else
    localtime_r(&now, &localTime);
#endif
    std::ostringstream stream;
    stream << std::put_time(&localTime, "%Y.%m.%d");
    return stream.str();
}

std::string playerName(const tempo::match::PlayerSpec& player) {
    if (!player.name.empty()) {
        return player.name;
    }
    if (player.engineDefinition.has_value() && !player.engineDefinition->name.empty()) {
        return player.engineDefinition->name;
    }
    return player.kind == tempo::match::PlayerKind::Human ? "Human" : "None";
}

std::string formatEval(const tempo::engine::SearchScore& score) {
    if (score.kind == tempo::engine::SearchScoreKind::Mate) {
        return "#" + std::to_string(score.value);
    }

    std::ostringstream stream;
    stream << (score.value >= 0 ? "+" : "") << std::fixed << std::setprecision(2)
           << (static_cast<double>(score.value) / 100.0);
    return stream.str();
}

std::string moveComment(const tempo::match::MoveRecord& record, bool includeTime) {
    if (!record.info.has_value()) {
        return {};
    }

    std::ostringstream stream;
    bool hasContent = false;
    if (record.info->score.has_value()) {
        stream << formatEval(*record.info->score);
        hasContent = true;
    }
    if (record.info->depth.has_value()) {
        if (hasContent) {
            stream << '/';
        }
        stream << *record.info->depth;
        hasContent = true;
    }
    if (includeTime && record.elapsedMs.has_value()) {
        if (hasContent) {
            stream << ' ';
        }
        stream << std::fixed << std::setprecision(1)
               << (static_cast<double>(*record.elapsedMs) / 1000.0) << 's';
    }

    return hasContent ? " {" + stream.str() + "}" : std::string();
}

}  // namespace

std::string write(const tempo::match::Game& game, const WriteOptions& options) {
    std::ostringstream pgn;
    pgn << "[Event \"" << options.event << "\"]\n";
    pgn << "[Site \"" << options.site << "\"]\n";
    pgn << "[Date \"" << options.dateOverride.value_or(todayDate()) << "\"]\n";
    pgn << "[Round \"" << options.round << "\"]\n";
    pgn << "[White \"" << playerName(game.whitePlayer()) << "\"]\n";
    pgn << "[Black \"" << playerName(game.blackPlayer()) << "\"]\n";
    pgn << "[Result \"" << tempo::match::resultToPgn(game.result()) << "\"]\n";
    pgn << "[TimeControl \"" << tempo::match::timeControlToPgn(game.timeControl()) << "\"]\n";
    if (!game.startPosition().openingSource.empty()) {
        pgn << "[OpeningSource \"" << game.startPosition().openingSource << "\"]\n";
    }
    if (!game.result().reason.empty()) {
        pgn << "[Termination \"" << game.result().reason << "\"]\n";
    }
    if (game.startPosition().board.toFen() != tempo::core::standardRules().initialBoard().toFen()) {
        pgn << "[SetUp \"1\"]\n";
        pgn << "[FEN \"" << game.startPosition().board.toFen() << "\"]\n";
    }
    pgn << '\n';

    const auto& moves = game.moveRecords();
    for (std::size_t index = 0; index < moves.size(); ++index) {
        if (index % 2U == 0U) {
            pgn << (index / 2U) + 1U << ". ";
        }
        pgn << moves[index].san;
        if (options.includeAnnotations) {
            pgn << moveComment(moves[index], options.includeTimeAnnotations);
        }
        if (index + 1U < moves.size()) {
            pgn << ' ';
        }
    }

    if (!moves.empty()) {
        pgn << ' ';
    }
    pgn << tempo::match::resultToPgn(game.result()) << '\n';
    return pgn.str();
}

std::string writeEpd(const tempo::core::Board& board) {
    std::ostringstream epd;
    const std::string fen = board.toFen();
    const std::size_t fieldEnd = fen.find_last_of(' ');
    const std::size_t fieldStart = fieldEnd == std::string::npos ? std::string::npos : fen.find_last_of(' ', fieldEnd - 1U);
    if (fieldStart == std::string::npos) {
        return fen;
    }

    epd << fen.substr(0, fieldStart);
    epd << " hmvc " << board.halfmoveClock() << ';';
    epd << " fmvn " << board.fullmoveNumber() << ';';
    return epd.str();
}

bool appendToFile(
    const tempo::match::Game& game,
    const std::string& path,
    const WriteOptions& options,
    std::string* errorMessage) {
    std::ofstream stream(path, std::ios::app);
    if (!stream.is_open()) {
        if (errorMessage != nullptr) {
            *errorMessage = "Failed to open PGN output file";
        }
        return false;
    }

    stream << write(game, options) << '\n';
    if (!stream.good()) {
        if (errorMessage != nullptr) {
            *errorMessage = "Failed to append PGN output";
        }
        return false;
    }

    return true;
}

}  // namespace tempo::pgn
