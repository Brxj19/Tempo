#pragma once

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QString>
#include <QStringList>

#include "gui/board/asset_search.hpp"

namespace tempo::gui {

enum class SoundCue {
    GameStart,
    Move,
    Capture,
    Check,
    LowTime,
    GameEnd,
    GameDraw,
    Error
};

class SoundPlayer {
public:
    void setAssetRoot(const QString& assetRoot) {
        assetRoot_ = normalizeAssetRoot(assetRoot);
    }

    void setEnabled(bool enabled) {
        enabled_ = enabled;
    }

    void setMuted(bool muted) {
        muted_ = muted;
    }

    void setVolume(int volumePercent) {
        volumePercent_ = volumePercent;
    }

    void setSoundSet(const QString& soundSet) {
        soundSet_ = soundSet.trimmed();
    }

    [[nodiscard]] bool canPlay() const {
#if defined(Q_OS_MACOS)
        return QFileInfo::exists(QStringLiteral("/usr/bin/afplay"));
#else
        return false;
#endif
    }

    [[nodiscard]] QString availabilityMessage() const {
        if (!enabled_ || muted_) {
            return {};
        }
        if (!canPlay()) {
            return QStringLiteral("Sound output is unavailable on this build; preferences are saved and playback stays muted.");
        }
        return {};
    }

    void play(SoundCue cue) const {
        if (!enabled_ || muted_ || !canPlay()) {
            return;
        }

        const QString path = resolveClip(cue);
        if (path.isEmpty()) {
            return;
        }

#if defined(Q_OS_MACOS)
        const QString volume = QString::number(qBound(0, volumePercent_, 100) / 100.0, 'f', 2);
        QProcess::startDetached(QStringLiteral("/usr/bin/afplay"), {QStringLiteral("-v"), volume, path});
#endif
    }

private:
    [[nodiscard]] QStringList preferredFileNames(SoundCue cue) const {
        switch (cue) {
        case SoundCue::GameStart:
            return {QStringLiteral("NewChallenge.mp3"), QStringLiteral("NewChallenge.ogg"), QStringLiteral("Confirmation.mp3"), QStringLiteral("Confirmation.ogg")};
        case SoundCue::Move:
            return {QStringLiteral("Move.mp3"), QStringLiteral("Move.ogg")};
        case SoundCue::Capture:
            return {QStringLiteral("Capture.mp3"), QStringLiteral("Capture.ogg")};
        case SoundCue::Check:
            return {QStringLiteral("Check.mp3"), QStringLiteral("Check.ogg")};
        case SoundCue::LowTime:
            return {QStringLiteral("LowTime.mp3"), QStringLiteral("LowTime.ogg")};
        case SoundCue::GameEnd:
            return {QStringLiteral("Victory.mp3"), QStringLiteral("Victory.ogg"), QStringLiteral("Defeat.mp3"), QStringLiteral("Defeat.ogg")};
        case SoundCue::GameDraw:
            return {QStringLiteral("Draw.mp3"), QStringLiteral("Draw.ogg")};
        case SoundCue::Error:
            return {QStringLiteral("Error.mp3"), QStringLiteral("Error.ogg"), QStringLiteral("GenericNotify.mp3"), QStringLiteral("GenericNotify.ogg")};
        }

        return {};
    }

    [[nodiscard]] QString resolveClip(SoundCue cue) const {
        for (const QString& root : runtimeAssetRoots(assetRoot_)) {
            const QDir soundRoot(QDir(root).filePath(QStringLiteral("sound")));
            if (!soundRoot.exists()) {
                continue;
            }

            QStringList setNames;
            if (!soundSet_.isEmpty()) {
                setNames.push_back(soundSet_);
            }
            const QFileInfoList directories = soundRoot.entryInfoList(
                QDir::Dirs | QDir::NoDotAndDotDot,
                QDir::Name | QDir::IgnoreCase);
            for (const QFileInfo& info : directories) {
                if (!setNames.contains(info.fileName())) {
                    setNames.push_back(info.fileName());
                }
            }

            for (const QString& setName : setNames) {
                const QDir directory(soundRoot.filePath(setName));
                if (!directory.exists()) {
                    continue;
                }
                for (const QString& fileName : preferredFileNames(cue)) {
                    const QString path = directory.filePath(fileName);
                    if (QFileInfo::exists(path)) {
                        return path;
                    }
                }
            }
        }
        return {};
    }

    QString assetRoot_;
    QString soundSet_ = QStringLiteral("standard");
    int volumePercent_ = 60;
    bool enabled_ = false;
    bool muted_ = false;
};

}  // namespace tempo::gui
