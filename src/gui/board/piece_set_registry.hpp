#pragma once

#include <string_view>
#include <vector>

#include <QString>

#include "core/board.hpp"

namespace tempo::gui {

struct PieceSet {
    QString id;
    QString displayName;
};

[[nodiscard]] const std::vector<PieceSet>& bundledPieceSets();
[[nodiscard]] QString defaultBundledPieceSetId();
[[nodiscard]] QString resolveBundledPieceSetId(const QString& requestedId);
[[nodiscard]] QString pieceResourcePath(std::string_view setId, tempo::core::Piece piece);

}  // namespace tempo::gui
