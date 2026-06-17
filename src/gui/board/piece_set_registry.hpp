#pragma once

#include <optional>
#include <string_view>
#include <vector>

#include <QIcon>
#include <QSize>
#include <QString>

#include "core/board.hpp"

namespace tempo::gui {

enum class PieceSetLayout {
    Standard,
    Mono,
    ColorSilhouette
};

struct PieceSet {
    QString id;
    QString displayName;
    QString directoryPath;
    PieceSetLayout layout = PieceSetLayout::Standard;
    bool embeddedFallback = false;
    bool userProvided = false;
};

[[nodiscard]] std::vector<PieceSet> discoverPieceSets(const QString& userAssetRoot = {});
[[nodiscard]] QString defaultPieceSetId(const QString& userAssetRoot = {});
[[nodiscard]] QString resolvePieceSetId(const QString& requestedId, const QString& userAssetRoot = {});
[[nodiscard]] std::optional<PieceSet> loadPieceSet(const QString& requestedId, const QString& userAssetRoot = {});
[[nodiscard]] QString pieceAssetPath(const PieceSet& pieceSet, tempo::core::Piece piece);
[[nodiscard]] QString pieceAssetPath(std::string_view setId, tempo::core::Piece piece, const QString& userAssetRoot = {});
[[nodiscard]] QIcon pieceSetThumbnail(const PieceSet& pieceSet, const QSize& size = QSize(96, 96));

}  // namespace tempo::gui
