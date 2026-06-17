#include "gui/board/asset_search.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

namespace tempo::gui {
namespace {

bool looksLikeAssetRoot(const QString& path) {
    if (path.isEmpty()) {
        return false;
    }

    const QDir directory(path);
    return directory.exists(QStringLiteral("piece")) ||
        directory.exists(QStringLiteral("board")) ||
        directory.exists(QStringLiteral("images/board")) ||
        directory.exists(QStringLiteral("sound")) ||
        directory.exists(QStringLiteral("font"));
}

QString cleanExistingDirectory(const QString& path) {
    QFileInfo info(path);
    if (info.exists() && info.isDir()) {
        return info.canonicalFilePath();
    }
    return QDir(path).absolutePath();
}

void appendCandidate(QStringList& results, const QString& candidate) {
    const QString normalized = normalizeAssetRoot(candidate);
    if (normalized.isEmpty() || results.contains(normalized)) {
        return;
    }
    results.push_back(normalized);
}

}  // namespace

QString normalizeAssetRoot(const QString& candidateRoot) {
    const QString trimmed = candidateRoot.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }

    const QString direct = cleanExistingDirectory(trimmed);
    if (looksLikeAssetRoot(direct)) {
        return direct;
    }

    const QString nestedAssets = cleanExistingDirectory(QDir(trimmed).filePath(QStringLiteral("assets")));
    if (looksLikeAssetRoot(nestedAssets)) {
        return nestedAssets;
    }

    return {};
}

QStringList runtimeAssetRoots(const QString& userAssetRoot) {
    QStringList results;

    appendCandidate(results, userAssetRoot);
    appendCandidate(results, QString::fromLocal8Bit(qgetenv("TEMPO_ASSET_ROOT")));

    const QString appDir = QCoreApplication::applicationDirPath();
    appendCandidate(results, QDir(appDir).filePath(QStringLiteral("assets")));
    appendCandidate(results, QDir(appDir).filePath(QStringLiteral("../assets")));
    appendCandidate(results, QDir(appDir).filePath(QStringLiteral("../../assets")));
    appendCandidate(results, QDir(appDir).filePath(QStringLiteral("../Resources/assets")));
    appendCandidate(results, QDir::current().filePath(QStringLiteral("assets")));

    return results;
}

}  // namespace tempo::gui
