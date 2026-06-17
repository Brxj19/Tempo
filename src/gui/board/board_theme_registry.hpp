#pragma once

#include <optional>
#include <vector>

#include <QColor>
#include <QIcon>
#include <QSize>
#include <QString>

namespace tempo::gui {

enum class BoardThemeKind {
    Colors,
    Texture
};

struct BoardThemeDefinition {
    QString id;
    QString displayName;
    BoardThemeKind kind = BoardThemeKind::Colors;
    QColor lightSquare;
    QColor darkSquare;
    QString texturePath;
    QString previewPath;
    bool userProvided = false;
};

[[nodiscard]] std::vector<BoardThemeDefinition> discoverBoardThemes(const QString& userAssetRoot = {});
[[nodiscard]] QString defaultBoardThemeId(const QString& userAssetRoot = {});
[[nodiscard]] QString resolveBoardThemeId(const QString& requestedId, const QString& userAssetRoot = {});
[[nodiscard]] std::optional<BoardThemeDefinition> loadBoardTheme(
    const QString& requestedId,
    const QString& userAssetRoot = {});
[[nodiscard]] QIcon boardThemeThumbnail(const BoardThemeDefinition& boardTheme, const QSize& size = QSize(96, 96));

}  // namespace tempo::gui
