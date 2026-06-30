#include "gui/board/piece_set_registry.hpp"

#include <algorithm>
#include <array>
#include <string>

#include <QDir>
#include <QPainter>
#include <QRegularExpression>
#include <QStringList>

#include <QtSvg/QSvgRenderer>

#include "gui/board/asset_search.hpp"

namespace tempo::gui {
namespace {

constexpr std::array<const char*, 12> kRequiredPieceFiles = {
    "wK.svg", "wQ.svg", "wR.svg", "wB.svg", "wN.svg", "wP.svg",
    "bK.svg", "bQ.svg", "bR.svg", "bB.svg", "bN.svg", "bP.svg",
};

constexpr std::array<const char*, 6> kMonoPieceFiles = {
    "K.svg", "Q.svg", "R.svg", "B.svg", "N.svg", "P.svg",
};

QString toDisplayName(const QString& id) {
    const QStringList parts = id.split(QRegularExpression(QStringLiteral("[-_/]+")), Qt::SkipEmptyParts);
    QStringList titledParts;
    titledParts.reserve(parts.size());
    for (QString part : parts) {
        if (part.isEmpty()) {
            continue;
        }
        part[0] = part[0].toUpper();
        titledParts.push_back(part);
    }
    return titledParts.join(' ');
}

bool hasCompleteStandardSet(const QDir& directory) {
    for (const char* fileName : kRequiredPieceFiles) {
        if (!directory.exists(QString::fromLatin1(fileName))) {
            return false;
        }
    }
    return true;
}

bool hasMonoSet(const QDir& directory) {
    for (const char* fileName : kMonoPieceFiles) {
        if (!directory.exists(QString::fromLatin1(fileName))) {
            return false;
        }
    }
    return true;
}

bool hasColorSilhouetteSet(const QDir& directory) {
    return directory.exists(QStringLiteral("w.svg")) && directory.exists(QStringLiteral("b.svg"));
}

std::optional<PieceSetLayout> detectPieceSetLayout(const QString& directoryPath, bool embeddedFallback) {
    if (embeddedFallback) {
        QDir directory(directoryPath);
        if (hasCompleteStandardSet(directory)) {
            return PieceSetLayout::Standard;
        }
        return std::nullopt;
    }

    const QDir directory(directoryPath);
    if (hasCompleteStandardSet(directory)) {
        return PieceSetLayout::Standard;
    }
    if (hasMonoSet(directory)) {
        return PieceSetLayout::Mono;
    }
    if (hasColorSilhouetteSet(directory)) {
        return PieceSetLayout::ColorSilhouette;
    }
    return std::nullopt;
}

char pieceTypeCode(tempo::core::PieceType pieceType) {
    switch (pieceType) {
    case tempo::core::PieceType::King:
        return 'K';
    case tempo::core::PieceType::Queen:
        return 'Q';
    case tempo::core::PieceType::Rook:
        return 'R';
    case tempo::core::PieceType::Bishop:
        return 'B';
    case tempo::core::PieceType::Knight:
        return 'N';
    case tempo::core::PieceType::Pawn:
        return 'P';
    case tempo::core::PieceType::None:
        break;
    }
    return '\0';
}

QString pieceDirectoryForRoot(const QString& root) {
    const QString pieceDirectory = QDir(root).filePath(QStringLiteral("piece"));
    return QDir(pieceDirectory).exists() ? pieceDirectory : QString{};
}

const PieceSet* findPieceSetById(const std::vector<PieceSet>& pieceSets, const QString& id) {
    const auto it = std::find_if(pieceSets.begin(), pieceSets.end(), [&id](const PieceSet& pieceSet) {
        return pieceSet.id == id;
    });
    return it == pieceSets.end() ? nullptr : &(*it);
}

std::vector<PieceSet> scanExternalPieceSets(const QString& userAssetRoot) {
    std::vector<PieceSet> pieceSets;
    QStringList seenIds;

    const QString normalizedUserRoot = normalizeAssetRoot(userAssetRoot);
    for (const QString& root : runtimeAssetRoots(userAssetRoot)) {
        const QString pieceDirectory = pieceDirectoryForRoot(root);
        if (pieceDirectory.isEmpty()) {
            continue;
        }

        const QFileInfoList directories = QDir(pieceDirectory).entryInfoList(
            QDir::Dirs | QDir::NoDotAndDotDot,
            QDir::Name | QDir::IgnoreCase);

        for (const QFileInfo& directoryInfo : directories) {
            const QString id = directoryInfo.fileName();
            if (seenIds.contains(id)) {
                continue;
            }

            const auto layout = detectPieceSetLayout(directoryInfo.absoluteFilePath(), false);
            if (!layout.has_value()) {
                continue;
            }

            seenIds.push_back(id);
            pieceSets.push_back({
                id,
                toDisplayName(id),
                directoryInfo.absoluteFilePath(),
                *layout,
                false,
                !normalizedUserRoot.isEmpty() && root == normalizedUserRoot,
            });
        }
    }

    std::stable_sort(pieceSets.begin(), pieceSets.end(), [](const PieceSet& left, const PieceSet& right) {
        if (left.id == QStringLiteral("rhosgfx")) {
            return true;
        }
        if (right.id == QStringLiteral("rhosgfx")) {
            return false;
        }
        return left.displayName.localeAwareCompare(right.displayName) < 0;
    });

    return pieceSets;
}

std::optional<PieceSet> embeddedFallbackPieceSet() {
    const QString directoryPath = QStringLiteral(":/pieces/rhosgfx");
    const auto layout = detectPieceSetLayout(directoryPath, true);
    if (!layout.has_value()) {
        return std::nullopt;
    }
    return PieceSet{
        QStringLiteral("rhosgfx"),
        QStringLiteral("Rhosgfx"),
        directoryPath,
        *layout,
        true,
        false,
    };
}

QString pieceFileName(const PieceSet& pieceSet, tempo::core::Piece piece) {
    if (piece.isNone()) {
        return {};
    }

    const char pieceCode = pieceTypeCode(piece.type);
    if (pieceCode == '\0') {
        return {};
    }

    switch (pieceSet.layout) {
    case PieceSetLayout::Standard:
        return QStringLiteral("%1%2.svg")
            .arg(piece.color == tempo::core::Color::White ? QLatin1String("w") : QLatin1String("b"))
            .arg(QChar::fromLatin1(pieceCode));
    case PieceSetLayout::Mono:
        return QStringLiteral("%1.svg").arg(QChar::fromLatin1(pieceCode));
    case PieceSetLayout::ColorSilhouette:
        return piece.color == tempo::core::Color::White ? QStringLiteral("w.svg") : QStringLiteral("b.svg");
    }

    return {};
}

QPixmap renderSvgToPixmap(const QString& path, const QSize& size) {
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

}  // namespace

std::vector<PieceSet> discoverPieceSets(const QString& userAssetRoot) {
    std::vector<PieceSet> pieceSets = scanExternalPieceSets(userAssetRoot);

    if (findPieceSetById(pieceSets, QStringLiteral("rhosgfx")) == nullptr) {
        if (const auto fallback = embeddedFallbackPieceSet(); fallback.has_value()) {
            pieceSets.push_back(*fallback);
        }
    }

    return pieceSets;
}

QString defaultPieceSetId(const QString& userAssetRoot) {
    const auto pieceSets = discoverPieceSets(userAssetRoot);
    if (const PieceSet* pieceSet = findPieceSetById(pieceSets, QStringLiteral("cburnett"))) {
        return pieceSet->id;
    }
    if (const PieceSet* pieceSet = findPieceSetById(pieceSets, QStringLiteral("rhosgfx"))) {
        return pieceSet->id;
    }

    return pieceSets.empty() ? QString{} : pieceSets.front().id;
}

QString resolvePieceSetId(const QString& requestedId, const QString& userAssetRoot) {
    const auto pieceSets = discoverPieceSets(userAssetRoot);
    if (findPieceSetById(pieceSets, requestedId) != nullptr) {
        return requestedId;
    }
    return defaultPieceSetId(userAssetRoot);
}

std::optional<PieceSet> loadPieceSet(const QString& requestedId, const QString& userAssetRoot) {
    const auto pieceSets = discoverPieceSets(userAssetRoot);
    const QString resolvedId = resolvePieceSetId(requestedId, userAssetRoot);
    if (const PieceSet* pieceSet = findPieceSetById(pieceSets, resolvedId); pieceSet != nullptr) {
        return *pieceSet;
    }
    return std::nullopt;
}

QString pieceAssetPath(const PieceSet& pieceSet, tempo::core::Piece piece) {
    const QString fileName = pieceFileName(pieceSet, piece);
    if (fileName.isEmpty()) {
        return {};
    }

    if (pieceSet.embeddedFallback) {
        return pieceSet.directoryPath + QStringLiteral("/") + fileName;
    }

    return QDir(pieceSet.directoryPath).filePath(fileName);
}

QString pieceAssetPath(std::string_view setId, tempo::core::Piece piece, const QString& userAssetRoot) {
    const QString requestedId = QString::fromUtf8(setId.data(), static_cast<int>(setId.size()));
    const auto pieceSet = loadPieceSet(requestedId, userAssetRoot);
    return pieceSet.has_value() ? pieceAssetPath(*pieceSet, piece) : QString{};
}

QIcon pieceSetThumbnail(const PieceSet& pieceSet, const QSize& size) {
    QPixmap pixmap(size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(pixmap.rect(), QColor(245, 245, 245, 32));

    const std::array<tempo::core::Piece, 4> samplePieces = {
        tempo::core::Piece{tempo::core::PieceType::King, tempo::core::Color::White},
        tempo::core::Piece{tempo::core::PieceType::Queen, tempo::core::Color::Black},
        tempo::core::Piece{tempo::core::PieceType::Knight, tempo::core::Color::White},
        tempo::core::Piece{tempo::core::PieceType::Pawn, tempo::core::Color::Black},
    };
    const std::array<QRect, 4> targetRects = {
        QRect(size.width() / 10, size.height() / 10, size.width() / 2, size.height() / 2),
        QRect(size.width() / 2, size.height() / 10, size.width() * 2 / 5, size.height() / 2),
        QRect(size.width() / 10, size.height() / 2, size.width() / 2, size.height() * 2 / 5),
        QRect(size.width() / 2, size.height() / 2, size.width() * 2 / 5, size.height() * 2 / 5),
    };

    for (std::size_t index = 0; index < samplePieces.size(); ++index) {
        const QString path = pieceAssetPath(pieceSet, samplePieces[index]);
        const QPixmap rendered = renderSvgToPixmap(path, targetRects[index].size());
        if (!rendered.isNull()) {
            painter.drawPixmap(targetRects[index], rendered, rendered.rect());
        }
    }

    painter.setPen(QPen(QColor(0, 0, 0, 48), 1));
    painter.drawRect(pixmap.rect().adjusted(0, 0, -1, -1));
    return QIcon(pixmap);
}

}  // namespace tempo::gui
