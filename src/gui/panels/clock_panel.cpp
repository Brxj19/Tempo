#include "gui/panels/clock_panel.hpp"

#include <array>

#include <QApplication>
#include <QGridLayout>
#include <QLabel>
#include <QStyle>

namespace tempo::gui {
namespace {

QString glyphForCapturedPiece(tempo::core::Color color, tempo::core::PieceType type) {
    const tempo::core::Piece piece{type, color};
    switch (piece.type) {
    case tempo::core::PieceType::King:
        return piece.color == tempo::core::Color::White ? QStringLiteral("\u2654") : QStringLiteral("\u265A");
    case tempo::core::PieceType::Queen:
        return piece.color == tempo::core::Color::White ? QStringLiteral("\u2655") : QStringLiteral("\u265B");
    case tempo::core::PieceType::Rook:
        return piece.color == tempo::core::Color::White ? QStringLiteral("\u2656") : QStringLiteral("\u265C");
    case tempo::core::PieceType::Bishop:
        return piece.color == tempo::core::Color::White ? QStringLiteral("\u2657") : QStringLiteral("\u265D");
    case tempo::core::PieceType::Knight:
        return piece.color == tempo::core::Color::White ? QStringLiteral("\u2658") : QStringLiteral("\u265E");
    case tempo::core::PieceType::Pawn:
        return piece.color == tempo::core::Color::White ? QStringLiteral("\u2659") : QStringLiteral("\u265F");
    case tempo::core::PieceType::None:
        return {};
    }

    return {};
}

}  // namespace

ClockPanel::ClockPanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QGridLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setHorizontalSpacing(12);
    layout->setVerticalSpacing(12);
    whiteName_ = new QLabel("White", this);
    whiteMaterial_ = new QLabel(this);
    whiteClock_ = new QLabel("--:--", this);
    blackName_ = new QLabel("Black", this);
    blackMaterial_ = new QLabel(this);
    blackClock_ = new QLabel("--:--", this);
    whiteName_->setProperty("tempoRole", "secondary");
    blackName_->setProperty("tempoRole", "secondary");
    whiteMaterial_->setProperty("tempoRole", "muted");
    blackMaterial_->setProperty("tempoRole", "muted");
    whiteClock_->setProperty("tempoRole", "clock");
    blackClock_->setProperty("tempoRole", "clock");

    QFont font = whiteClock_->font();
    font.setPointSizeF(font.pointSizeF() + 4.0);
    font.setBold(true);
    const QString monoFamily = qApp->property("tempo/monoFontFamily").toString();
    if (!monoFamily.isEmpty()) {
        font.setFamily(monoFamily);
    }
    whiteClock_->setFont(font);
    blackClock_->setFont(font);

    layout->addWidget(whiteName_, 0, 0);
    layout->addWidget(whiteClock_, 0, 1);
    layout->addWidget(whiteMaterial_, 1, 0, 1, 2);
    layout->addWidget(blackName_, 2, 0);
    layout->addWidget(blackClock_, 2, 1);
    layout->addWidget(blackMaterial_, 3, 0, 1, 2);
}

void ClockPanel::setPlayers(const QString& white, const QString& black) {
    whiteName_->setText(white);
    blackName_->setText(black);
}

void ClockPanel::setBoardContext(const tempo::core::Board& board) {
    whiteMaterial_->setText(materialAdvantageText(board, tempo::core::Color::White));
    blackMaterial_->setText(materialAdvantageText(board, tempo::core::Color::Black));
}

void ClockPanel::setClockStates(
    const tempo::match::ClockState& white,
    const tempo::match::ClockState& black,
    tempo::core::Color sideToMove,
    int warningThresholdMs) {
    whiteClock_->setText(formatClock(white));
    blackClock_->setText(formatClock(black));
    applyWarningStyle(whiteClock_, white, warningThresholdMs, sideToMove == tempo::core::Color::White);
    applyWarningStyle(blackClock_, black, warningThresholdMs, sideToMove == tempo::core::Color::Black);
}

QString ClockPanel::formatClock(const tempo::match::ClockState& state) {
    if (!state.remainingMs.has_value()) {
        return QStringLiteral("--:--");
    }

    const int totalSeconds = *state.remainingMs / 1000;
    const int minutes = totalSeconds / 60;
    const int seconds = totalSeconds % 60;
    const int tenths = (*state.remainingMs % 1000) / 100;
    if (minutes == 0) {
        return QString("%1.%2").arg(seconds, 2, 10, QChar('0')).arg(tenths);
    }
    return QString("%1:%2").arg(minutes, 2, 10, QChar('0')).arg(seconds, 2, 10, QChar('0'));
}

QString ClockPanel::materialAdvantageText(const tempo::core::Board& board, tempo::core::Color side) {
    std::array<int, 7> whiteCounts{};
    std::array<int, 7> blackCounts{};
    for (int rank = 0; rank < 8; ++rank) {
        for (int file = 0; file < 8; ++file) {
            const tempo::core::Piece piece = board.pieceAt(tempo::core::makeSquare(file, rank));
            if (piece.isNone()) {
                continue;
            }
            auto& counts = piece.color == tempo::core::Color::White ? whiteCounts : blackCounts;
            ++counts[static_cast<int>(piece.type)];
        }
    }

    const std::array<tempo::core::PieceType, 5> order = {
        tempo::core::PieceType::Queen,
        tempo::core::PieceType::Rook,
        tempo::core::PieceType::Bishop,
        tempo::core::PieceType::Knight,
        tempo::core::PieceType::Pawn
    };
    QStringList icons;
    for (const tempo::core::PieceType type : order) {
        const int index = static_cast<int>(type);
        const int whiteCount = whiteCounts[index];
        const int blackCount = blackCounts[index];
        const int diff = side == tempo::core::Color::White ? whiteCount - blackCount : blackCount - whiteCount;
        if (diff <= 0) {
            continue;
        }
        const tempo::core::Color capturedColor =
            side == tempo::core::Color::White ? tempo::core::Color::Black : tempo::core::Color::White;
        for (int count = 0; count < diff; ++count) {
            icons.push_back(glyphForCapturedPiece(capturedColor, type));
        }
    }
    return icons.join(' ');
}

void ClockPanel::applyWarningStyle(
    QLabel* label,
    const tempo::match::ClockState& state,
    int thresholdMs,
    bool active) {
    label->setProperty("tempoActive", active);
    label->setProperty(
        "tempoWarning",
        active && state.remainingMs.has_value() && *state.remainingMs <= thresholdMs);
    label->style()->unpolish(label);
    label->style()->polish(label);
}

}  // namespace tempo::gui
