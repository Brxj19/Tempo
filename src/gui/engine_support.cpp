#include "gui/engine_support.hpp"

#include "core/notation.hpp"
#include "engine/cecp.hpp"
#include "engine/uci.hpp"

namespace tempo::gui {

std::unique_ptr<tempo::engine::Engine> createEngineInstance(
    const tempo::engine::EngineDefinition& definition) {
    if (definition.protocol == tempo::engine::EngineProtocol::Cecp) {
        return std::make_unique<tempo::engine::CecpEngine>(definition);
    }
    return std::make_unique<tempo::engine::UciEngine>(definition);
}

QString formatScore(const tempo::engine::SearchInfo& info) {
    if (!info.score.has_value()) {
        return "--";
    }

    if (info.score->kind == tempo::engine::SearchScoreKind::Mate) {
        return QString("#%1").arg(info.score->value);
    }

    return QString("%1%2")
        .arg(info.score->value >= 0 ? "+" : "")
        .arg(QString::number(static_cast<double>(info.score->value) / 100.0, 'f', 2));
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
    line.score = formatScore(info);
    line.nodes = info.nodes.has_value() ? QString::number(*info.nodes) : "--";
    line.nps = info.nps.has_value() ? QString::number(*info.nps) : "--";
    line.hashfull = info.hashfull.has_value() ? QString::number(*info.hashfull) : "--";
    line.pvSan = pvToSan(position, info.pv);
    return line;
}

}  // namespace tempo::gui
