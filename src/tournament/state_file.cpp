#include "tournament/state_file.hpp"

#include <set>

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>

#include "core/notation.hpp"
#include "pgn/pgn.hpp"

namespace tempo::tournament {
namespace {

QJsonArray participantNames(const TournamentConfig& config) {
    QJsonArray names;
    for (const TournamentParticipant& participant : config.participants) {
        names.append(QString::fromStdString(participantName(participant)));
    }
    return names;
}

QJsonObject toJson(const CompletedGame& game) {
    QJsonObject object;
    object["id"] = game.spec.id;
    object["whiteIndex"] = game.whiteParticipantIndex;
    object["blackIndex"] = game.blackParticipantIndex;
    object["round"] = game.spec.round;
    object["matchId"] = game.spec.matchId;
    object["pairId"] = game.spec.pairId;
    object["resultOutcome"] = static_cast<int>(game.result.outcome);
    object["resultTermination"] = static_cast<int>(game.result.termination);
    object["reason"] = QString::fromStdString(game.result.reason);
    object["openingSource"] = QString::fromStdString(game.startPosition.openingSource);
    object["startFen"] = QString::fromStdString(game.startPosition.board.toFen());

    std::string moves;
    tempo::core::Board board = game.startPosition.board;
    for (const tempo::match::MoveRecord& record : game.moves) {
        moves += (moves.empty() ? "" : " ") + tempo::core::moveToUci(record.move, board);
        board.makeMove(record.move);
    }
    object["moves"] = QString::fromStdString(moves);
    return object;
}

CompletedGame fromJson(const QJsonObject& object) {
    CompletedGame game;
    game.spec.id = object["id"].toInt(-1);
    game.spec.round = object["round"].toInt(1);
    game.spec.matchId = object["matchId"].toInt();
    game.spec.pairId = object["pairId"].toInt(game.spec.id / 2);
    game.whiteParticipantIndex = object["whiteIndex"].toInt(-1);
    game.blackParticipantIndex = object["blackIndex"].toInt(-1);
    game.spec.whiteIndex = game.whiteParticipantIndex;
    game.spec.blackIndex = game.blackParticipantIndex;
    game.result.outcome = static_cast<tempo::match::GameOutcome>(object["resultOutcome"].toInt());
    game.result.termination = static_cast<tempo::match::GameTermination>(object["resultTermination"].toInt());
    game.result.reason = object["reason"].toString().toStdString();

    game.startPosition = tempo::match::StartPosition::standard();
    game.startPosition.openingSource = object["openingSource"].toString().toStdString();
    const auto start = tempo::core::Board::fromFen(object["startFen"].toString().toStdString());
    if (start.hasValue()) {
        game.startPosition.board = start.value();
    }
    tempo::core::Board board = game.startPosition.board;
    for (const QString& uci : object["moves"].toString().split(' ', Qt::SkipEmptyParts)) {
        const auto move = tempo::core::moveFromUci(uci.toStdString(), board);
        if (!move.hasValue()) {
            break;
        }
        tempo::match::MoveRecord record;
        record.side = board.sideToMove();
        record.move = move.value();
        record.san = tempo::core::moveToSan(move.value(), board);
        board.makeMove(move.value());
        game.moves.push_back(std::move(record));
    }
    return game;
}

bool isParticipant(const TournamentConfig& config, int index) {
    return index >= 0 && index < static_cast<int>(config.participants.size());
}

bool isFinished(const tempo::match::GameResult& result) {
    return result.outcome == tempo::match::GameOutcome::WhiteWin ||
        result.outcome == tempo::match::GameOutcome::BlackWin || result.outcome == tempo::match::GameOutcome::Draw;
}

}  // namespace

std::string participantName(const TournamentParticipant& participant) {
    if (!participant.name.empty()) {
        return participant.name;
    }
    return participant.engine.name.empty() ? participant.engine.detectedName : participant.engine.name;
}

std::string gameAsPgn(const TournamentConfig& config, const CompletedGame& game) {
    tempo::pgn::GameRecord record;
    record.white.kind = tempo::match::PlayerKind::Engine;
    record.black.kind = tempo::match::PlayerKind::Engine;
    record.white.name = participantName(config.participants[static_cast<std::size_t>(game.whiteParticipantIndex)]);
    record.black.name = participantName(config.participants[static_cast<std::size_t>(game.blackParticipantIndex)]);
    record.timeControl = config.timeControl;
    record.startPosition = game.startPosition;
    record.result = game.result;
    record.moves = game.moves;

    tempo::pgn::WriteOptions options;
    options.includeAnnotations = true;
    options.includeTimeAnnotations = false;
    options.round = std::to_string(game.spec.round);
    return tempo::pgn::write(record, options);
}

tempo::core::Expected<std::vector<CompletedGame>, std::string> loadStateFile(const TournamentConfig& config) {
    std::vector<CompletedGame> games;
    QFile file(QString::fromStdString(config.statePath));
    if (config.statePath.empty() || !file.exists() || file.size() == 0) {
        return games;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        return std::string("The state file can't be opened");
    }
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject()) {
        return std::string("The state file is damaged. Move it away to start again");
    }

    const QJsonObject root = document.object();
    const std::string otherTournament = "The state file belongs to another tournament. Choose another file to start a new one";
    // Files of older versions don't say which tournament they are from
    if ((root.contains("participants") && root["participants"].toArray() != participantNames(config)) ||
        root["type"].toInt(static_cast<int>(config.type)) != static_cast<int>(config.type) ||
        root["gamesPerEncounter"].toInt(config.gamesPerEncounter) != config.gamesPerEncounter) {
        return otherTournament;
    }
    std::set<int> ids;
    for (const QJsonValue& value : root["completedGames"].toArray()) {
        CompletedGame game = fromJson(value.toObject());
        if (game.spec.id < 0 || !isParticipant(config, game.whiteParticipantIndex) ||
            !isParticipant(config, game.blackParticipantIndex) ||
            game.whiteParticipantIndex == game.blackParticipantIndex) {
            return otherTournament;
        }
        if (!isFinished(game.result) || !ids.insert(game.spec.id).second) {
            continue;
        }
        game.pgn = gameAsPgn(config, game);
        games.push_back(std::move(game));
    }
    return games;
}

bool saveStateFile(const TournamentConfig& config, const std::vector<CompletedGame>& games) {
    if (config.statePath.empty()) {
        return true;
    }
    QJsonArray completed;
    for (const CompletedGame& game : games) {
        completed.append(toJson(game));
    }
    QJsonObject root;
    root["participants"] = participantNames(config);
    root["type"] = static_cast<int>(config.type);
    root["gamesPerEncounter"] = config.gamesPerEncounter;
    root["completedGames"] = completed;

    QSaveFile file(QString::fromStdString(config.statePath));
    return file.open(QIODevice::WriteOnly) &&
        file.write(QJsonDocument(root).toJson(QJsonDocument::Compact)) >= 0 && file.commit();
}

}  // namespace tempo::tournament
