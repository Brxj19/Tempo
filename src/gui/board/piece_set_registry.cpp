#include "gui/board/piece_set_registry.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <string>

#include <QDir>
#include <QFileInfoList>
#include <QStringList>

namespace tempo::gui {
namespace {

constexpr std::array<const char*, 12> kRequiredPieceFiles = {
    "wK.svg", "wQ.svg", "wR.svg", "wB.svg", "wN.svg", "wP.svg",
    "bK.svg", "bQ.svg", "bR.svg", "bB.svg", "bN.svg", "bP.svg",
};

QString resourceRoot() {
    return QStringLiteral(":/pieces");
}

QString toDisplayName(const QString& id) {
    const QStringList parts = id.split('-', Qt::SkipEmptyParts);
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

bool hasCompletePieceSet(const QString& id) {
    QDir directory(resourceRoot() + "/" + id);
    for (const char* fileName : kRequiredPieceFiles) {
        if (!directory.exists(QString::fromLatin1(fileName))) {
            return false;
        }
    }
    return true;
}

const PieceSet* findPieceSetById(const QString& id) {
    const auto& pieceSets = bundledPieceSets();
    const auto it = std::find_if(pieceSets.begin(), pieceSets.end(), [&id](const PieceSet& pieceSet) {
        return pieceSet.id == id;
    });
    return it == pieceSets.end() ? nullptr : &(*it);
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

std::vector<PieceSet> loadBundledPieceSets() {
    std::vector<PieceSet> pieceSets;
    QDir root(resourceRoot());
    const QFileInfoList directories = root.entryInfoList(
        QDir::Dirs | QDir::NoDotAndDotDot,
        QDir::Name | QDir::IgnoreCase);

    pieceSets.reserve(static_cast<std::size_t>(directories.size()));
    for (const QFileInfo& directoryInfo : directories) {
        const QString id = directoryInfo.fileName();
        if (!hasCompletePieceSet(id)) {
            continue;
        }

        pieceSets.push_back({id, toDisplayName(id)});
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

}  // namespace

const std::vector<PieceSet>& bundledPieceSets() {
    static const std::vector<PieceSet> pieceSets = loadBundledPieceSets();
    return pieceSets;
}

QString defaultBundledPieceSetId() {
    if (const PieceSet* pieceSet = findPieceSetById(QStringLiteral("rhosgfx"))) {
        return pieceSet->id;
    }

    const auto& pieceSets = bundledPieceSets();
    return pieceSets.empty() ? QString{} : pieceSets.front().id;
}

QString resolveBundledPieceSetId(const QString& requestedId) {
    if (findPieceSetById(requestedId) != nullptr) {
        return requestedId;
    }
    return defaultBundledPieceSetId();
}

QString pieceResourcePath(std::string_view setId, tempo::core::Piece piece) {
    if (piece.isNone()) {
        return {};
    }

    const QString requestedId = QString::fromUtf8(setId.data(), static_cast<int>(setId.size()));
    const QString resolvedId = resolveBundledPieceSetId(requestedId);
    if (resolvedId.isEmpty()) {
        return {};
    }

    const char pieceCode = pieceTypeCode(piece.type);
    if (pieceCode == '\0') {
        return {};
    }

    std::string fileName;
    fileName.reserve(6);
    fileName.push_back(piece.color == tempo::core::Color::White ? 'w' : 'b');
    fileName.push_back(pieceCode);
    fileName += ".svg";

    return QStringLiteral(":/pieces/%1/%2")
        .arg(resolvedId, QString::fromUtf8(fileName.data(), static_cast<int>(fileName.size())));
}

}  // namespace tempo::gui
