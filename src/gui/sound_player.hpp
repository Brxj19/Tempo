#pragma once

#include <optional>

#include <QDir>
#include <QFileInfo>
#include <QList>
#include <QProcess>
#include <QStandardPaths>
#include <QString>
#include <QStringList>

#include "core/board.hpp"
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

/// The sound of a move that led to this position. A check is more important to hear than a capture.
[[nodiscard]] inline SoundCue moveCue(const tempo::core::Move& move, const tempo::core::Board& after) {
    if (after.isInCheck(after.sideToMove())) {
        return SoundCue::Check;
    }
    return tempo::core::isCaptureMove(move) ? SoundCue::Capture : SoundCue::Move;
}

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

    /// A program that plays a sound file, with everything it has to be told.
    struct Command {
        QString program;
        QStringList arguments;
    };

    /// Tempo has no sound output of its own, it uses what the system has.
    [[nodiscard]] static std::optional<Command> playCommand(const QString& path, int volumePercent) {
        const int percent = qBound(0, volumePercent, 100);
        const QString share = QString::number(percent / 100.0, 'f', 2);
#if defined(Q_OS_MACOS)
        const QList<Command> players = {{"afplay", {"-v", share, path}}};
#elif defined(Q_OS_UNIX)
        const QList<Command> players = {
            {"pw-play", {"--volume", share, path}},
            {"paplay", {"--volume", QString::number(kFullPulseVolume * percent / 100), path}},
            {"ffplay", {"-nodisp", "-autoexit", "-loglevel", "quiet", "-volume", QString::number(percent), path}},
            {"mpv", {"--no-config", "--no-video", "--really-quiet", "--volume=" + QString::number(percent), path}}};
#else
        const QList<Command> players;
#endif
        for (const Command& player : players) {
            const QString program = QStandardPaths::findExecutable(player.program);
            if (!program.isEmpty()) {
                return Command{program, player.arguments};
            }
        }
        return std::nullopt;
    }

    [[nodiscard]] static bool canPlay() {
        return playCommand({}, 0).has_value();
    }

    void play(SoundCue cue) const {
        if (!enabled_ || muted_) {
            return;
        }

        const QString path = resolveClip(cue);
        if (path.isEmpty()) {
            return;
        }

        if (const std::optional<Command> command = playCommand(path, volumePercent_)) {
            QProcess player;
            player.setProgram(command->program);
            player.setArguments(command->arguments);
            // A player's messages don't belong in the terminal that Tempo was started from
            player.setStandardOutputFile(QProcess::nullDevice());
            player.setStandardErrorFile(QProcess::nullDevice());
            player.startDetached();
        }
    }

    /// The file for a sound, or nothing when no sound set has it.
    [[nodiscard]] QString clipFor(SoundCue cue) const {
        return resolveClip(cue);
    }

private:
    // macOS can't play Ogg files, and the Linux players can't always play MP3
#if defined(Q_OS_MACOS)
    static constexpr const char* kClipTypes[] = {".mp3", ".ogg"};
#else
    static constexpr const char* kClipTypes[] = {".ogg", ".mp3"};
#endif
    static constexpr int kFullPulseVolume = 65536;

    [[nodiscard]] QStringList preferredClipNames(SoundCue cue) const {
        switch (cue) {
        case SoundCue::GameStart:
            return {"NewChallenge", "Confirmation"};
        case SoundCue::Move:
            return {"Move"};
        case SoundCue::Capture:
            return {"Capture"};
        case SoundCue::Check:
            return {"Check"};
        case SoundCue::LowTime:
            return {"LowTime"};
        case SoundCue::GameEnd:
            return {"Victory", "Defeat"};
        case SoundCue::GameDraw:
            return {"Draw"};
        case SoundCue::Error:
            return {"Error", "GenericNotify"};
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
            // A set doesn't need every sound. What it leaves out comes from the standard set.
            if (!setNames.contains(QStringLiteral("standard"))) {
                setNames.push_back(QStringLiteral("standard"));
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
                for (const QString& clip : preferredClipNames(cue)) {
                    for (const char* type : kClipTypes) {
                        const QString path = directory.filePath(clip + type);
                        if (QFileInfo::exists(path)) {
                            return path;
                        }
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
