#include "gui/board/board_theme_registry.hpp"

#include <algorithm>
#include <array>

#include <QDir>
#include <QDirIterator>
#include <QPainter>
#include <QPixmap>
#include <QRegularExpression>

#include <QtSvg/QSvgRenderer>

#include "gui/board/asset_search.hpp"

namespace tempo::gui {
namespace {

constexpr std::array<const char*, 3> kImageExtensions = {".png", ".jpg", ".jpeg"};

QString titleCase(QString text) {
    if (text.isEmpty()) {
        return text;
    }

    const QStringList parts = text.split(QRegularExpression(QStringLiteral("[-_/]+")), Qt::SkipEmptyParts);
    QStringList titled;
    titled.reserve(parts.size());
    for (QString part : parts) {
        if (part.isEmpty()) {
            continue;
        }
        part[0] = part[0].toUpper();
        titled.push_back(part);
    }
    return titled.join(' ');
}

std::vector<BoardThemeDefinition> builtInThemes() {
    return {
        {QStringLiteral("classic"), QStringLiteral("Classic"), BoardThemeKind::Colors,
         QColor("#f0d9b5"), QColor("#b58863"), {}, {}, false},
        {QStringLiteral("forest"), QStringLiteral("Forest"), BoardThemeKind::Colors,
         QColor("#f4f1de"), QColor("#5b8c5a"), {}, {}, false},
        {QStringLiteral("slate"), QStringLiteral("Slate"), BoardThemeKind::Colors,
         QColor("#d8dee9"), QColor("#4c566a"), {}, {}, false},
    };
}

bool isSupportedTexture(const QString& filePath) {
    const QString lower = filePath.toLower();
    if (lower.contains(QStringLiteral(".thumbnail.")) ||
        lower.contains(QStringLiteral(".orig.")) ||
        lower.contains(QStringLiteral(".current-premove.")) ||
        lower.contains(QStringLiteral(".last-move.")) ||
        lower.contains(QStringLiteral(".move-dest.")) ||
        lower.contains(QStringLiteral(".selected."))) {
        return false;
    }

    if (lower.endsWith(QStringLiteral(".svg"))) {
        return true;
    }

    return std::any_of(kImageExtensions.begin(), kImageExtensions.end(), [&lower](const char* extension) {
        return lower.endsWith(QString::fromLatin1(extension));
    });
}

QString boardDirectoryForRoot(const QString& root) {
    const QDir directory(root);
    const QString direct = directory.filePath(QStringLiteral("board"));
    if (QDir(direct).exists()) {
        return direct;
    }

    const QString legacy = directory.filePath(QStringLiteral("images/board"));
    if (QDir(legacy).exists()) {
        return legacy;
    }

    return {};
}

QString texturePreviewPath(const QString& texturePath) {
    const QFileInfo info(texturePath);
    const QString candidate = info.dir().filePath(info.completeBaseName() + QStringLiteral(".thumbnail.") + info.suffix());
    return QFileInfo::exists(candidate) ? candidate : texturePath;
}

QPixmap loadTexturePreview(const QString& path, const QSize& size) {
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        return {};
    }

    if (path.endsWith(QStringLiteral(".svg"), Qt::CaseInsensitive)) {
        QSvgRenderer renderer(path);
        if (!renderer.isValid()) {
            return {};
        }

        QPixmap pixmap(size);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        renderer.render(&painter, QRect(QPoint(0, 0), size));
        return pixmap;
    }

    QPixmap pixmap(path);
    if (pixmap.isNull()) {
        return {};
    }
    return pixmap.scaled(size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
}

std::vector<BoardThemeDefinition> scanTextureThemes(const QString& userAssetRoot) {
    std::vector<BoardThemeDefinition> themes;
    QStringList seenIds;

    for (const QString& root : runtimeAssetRoots(userAssetRoot)) {
        const QString boardDirectory = boardDirectoryForRoot(root);
        if (boardDirectory.isEmpty()) {
            continue;
        }

        QDirIterator iterator(boardDirectory, QDir::Files, QDirIterator::Subdirectories);
        while (iterator.hasNext()) {
            const QString filePath = iterator.next();
            if (!isSupportedTexture(filePath)) {
                continue;
            }

            const QFileInfo fileInfo(filePath);
            const QString relativePath = QDir(boardDirectory).relativeFilePath(filePath);
            const QString id = QStringLiteral("texture/%1").arg(relativePath.left(relativePath.lastIndexOf('.')));
            if (seenIds.contains(id)) {
                continue;
            }

            seenIds.push_back(id);
            themes.push_back({
                id,
                titleCase(fileInfo.completeBaseName()),
                BoardThemeKind::Texture,
                {},
                {},
                filePath,
                texturePreviewPath(filePath),
                root == normalizeAssetRoot(userAssetRoot),
            });
        }
    }

    std::sort(themes.begin(), themes.end(), [](const BoardThemeDefinition& left, const BoardThemeDefinition& right) {
        return left.displayName.localeAwareCompare(right.displayName) < 0;
    });
    return themes;
}

const BoardThemeDefinition* findById(
    const std::vector<BoardThemeDefinition>& boardThemes,
    const QString& id) {
    const auto it = std::find_if(boardThemes.begin(), boardThemes.end(), [&id](const BoardThemeDefinition& boardTheme) {
        return boardTheme.id == id;
    });
    return it == boardThemes.end() ? nullptr : &(*it);
}

}  // namespace

std::vector<BoardThemeDefinition> discoverBoardThemes(const QString& userAssetRoot) {
    std::vector<BoardThemeDefinition> boardThemes = builtInThemes();
    std::vector<BoardThemeDefinition> textureThemes = scanTextureThemes(userAssetRoot);
    boardThemes.insert(boardThemes.end(), textureThemes.begin(), textureThemes.end());
    return boardThemes;
}

QString defaultBoardThemeId(const QString& userAssetRoot) {
    const auto boardThemes = discoverBoardThemes(userAssetRoot);
    const BoardThemeDefinition* woodTexture = findById(boardThemes, QStringLiteral("texture/wood"));
    if (woodTexture != nullptr) {
        return woodTexture->id;
    }
    const BoardThemeDefinition* preferred = findById(boardThemes, QStringLiteral("classic"));
    if (preferred != nullptr) {
        return preferred->id;
    }
    return boardThemes.empty() ? QString{} : boardThemes.front().id;
}

QString resolveBoardThemeId(const QString& requestedId, const QString& userAssetRoot) {
    const auto boardThemes = discoverBoardThemes(userAssetRoot);
    if (findById(boardThemes, requestedId) != nullptr) {
        return requestedId;
    }
    return defaultBoardThemeId(userAssetRoot);
}

std::optional<BoardThemeDefinition> loadBoardTheme(const QString& requestedId, const QString& userAssetRoot) {
    const auto boardThemes = discoverBoardThemes(userAssetRoot);
    const QString resolvedId = resolveBoardThemeId(requestedId, userAssetRoot);
    if (const BoardThemeDefinition* boardTheme = findById(boardThemes, resolvedId); boardTheme != nullptr) {
        return *boardTheme;
    }
    return std::nullopt;
}

QIcon boardThemeThumbnail(const BoardThemeDefinition& boardTheme, const QSize& size) {
    QPixmap pixmap(size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);

    const QRect previewRect = pixmap.rect().adjusted(4, 4, -4, -4);
    painter.setPen(QPen(QColor(0, 0, 0, 48), 1));

    if (boardTheme.kind == BoardThemeKind::Texture) {
        const QPixmap texture = loadTexturePreview(boardTheme.previewPath.isEmpty() ? boardTheme.texturePath : boardTheme.previewPath, previewRect.size());
        if (!texture.isNull()) {
            painter.drawPixmap(previewRect, texture, texture.rect());
            painter.drawRect(previewRect);
            return QIcon(pixmap);
        }
    }

    const int halfWidth = previewRect.width() / 2;
    const int halfHeight = previewRect.height() / 2;
    painter.fillRect(QRect(previewRect.left(), previewRect.top(), halfWidth, halfHeight), boardTheme.lightSquare);
    painter.fillRect(QRect(previewRect.left() + halfWidth, previewRect.top(), previewRect.width() - halfWidth, halfHeight), boardTheme.darkSquare);
    painter.fillRect(QRect(previewRect.left(), previewRect.top() + halfHeight, halfWidth, previewRect.height() - halfHeight), boardTheme.darkSquare);
    painter.fillRect(QRect(previewRect.left() + halfWidth, previewRect.top() + halfHeight, previewRect.width() - halfWidth, previewRect.height() - halfHeight), boardTheme.lightSquare);
    painter.drawRect(previewRect);

    return QIcon(pixmap);
}

}  // namespace tempo::gui
