#include "gui/engine_support.hpp"

#include <algorithm>

#include <QProcess>
#include <QStringList>

#include "core/notation.hpp"
#include "engine/cecp.hpp"
#include "engine/uci.hpp"
#include "gui/board/eval_bar.hpp"

namespace tempo::gui {

std::unique_ptr<tempo::engine::Engine> createEngineInstance(
    const tempo::engine::EngineDefinition& definition) {
    if (definition.protocol == tempo::engine::EngineProtocol::Cecp) {
        return std::make_unique<tempo::engine::CecpEngine>(definition);
    }
    return std::make_unique<tempo::engine::UciEngine>(definition);
}

QString argumentsToText(const std::vector<std::string>& arguments) {
    QStringList words;
    for (const std::string& argument : arguments) {
        QString word = QString::fromStdString(argument);
        const bool hasSpace = std::any_of(word.cbegin(), word.cend(), [](QChar ch) { return ch.isSpace(); });
        // This is how QProcess::splitCommand() wants a quote that is part of the word
        word.replace('"', QStringLiteral("\"\"\""));
        words.push_back(hasSpace ? '"' + word + '"' : word);
    }
    return words.join(' ');
}

std::vector<std::string> argumentsFromText(const QString& text) {
    std::vector<std::string> arguments;
    for (const QString& argument : QProcess::splitCommand(text)) {
        arguments.push_back(argument.toStdString());
    }
    return arguments;
}

QString formatScore(const tempo::engine::SearchScore& score) {
    if (score.kind == tempo::engine::SearchScoreKind::Mate) {
        return QStringLiteral("#%1").arg(score.value);
    }

    return QStringLiteral("%1%2")
        .arg(score.value > 0 ? "+" : "")
        .arg(static_cast<double>(score.value) / 100.0, 0, 'f', 2);
}

QString pvToSan(
    const tempo::core::Board& board,
    const std::vector<tempo::core::Move>& pv) {
    tempo::core::Board probe = board;
    QStringList sanMoves;
    for (const tempo::core::Move& move : pv) {
        sanMoves.push_back(QString::fromStdString(tempo::core::moveToSan(move, probe)));
        probe.makeMove(move);
    }
    return sanMoves.join(' ');
}

EngineOutputLine makeEngineOutputLine(
    const QString& source,
    bool analysis,
    const tempo::core::Board& position,
    const tempo::engine::SearchInfo& info) {
    EngineOutputLine line;
    line.source = source;
    line.analysis = analysis;
    line.multiPv = info.multiPv.value_or(1);
    line.depth = info.depth.has_value() ? QString::number(*info.depth) : "--";
    if (info.score.has_value()) {
        line.whiteScore = whiteScore(*info.score, position.sideToMove());
    }
    line.score = line.whiteScore.has_value() ? formatScore(*line.whiteScore) : QStringLiteral("--");
    line.nodes = info.nodes;
    line.nps = info.nps;
    line.hashfull = info.hashfull;
    line.pvSan = pvToSan(position, info.pv);
    line.pv = info.pv;
    return line;
}

}  // namespace tempo::gui
