#pragma once

#include <array>
#include <optional>

#include <QDialog>

#include "core/board.hpp"
#include "gui/settings.hpp"
#include "match/game.hpp"

class QCheckBox;
class QComboBox;
class QButtonGroup;
class QLabel;
class QLineEdit;

namespace tempo::gui {

class BoardWidget;

class PositionEditorDialog : public QDialog {
    Q_OBJECT

public:
    explicit PositionEditorDialog(
        const tempo::core::Board& initialBoard,
        const GuiPreferences& preferences,
        QWidget* parent = nullptr);

    [[nodiscard]] tempo::core::Expected<tempo::match::StartPosition, QString> startPosition() const;

protected:
    void accept() override;

private:
    void setFromBoard(const tempo::core::Board& board);
    void setSelectedPiece(std::optional<tempo::core::Piece> piece);
    void updateBoardWidget();
    void updateFenPreview();
    [[nodiscard]] QString buildFenString(QString* errorMessage = nullptr) const;
    [[nodiscard]] std::optional<int> findRookFile(
        tempo::core::Color color,
        bool kingSide) const;

    BoardWidget* boardWidget_ = nullptr;
    QButtonGroup* pieceButtonGroup_ = nullptr;
    QComboBox* sideToMoveBox_ = nullptr;
    QComboBox* variantBox_ = nullptr;
    QCheckBox* whiteKingSide_ = nullptr;
    QCheckBox* whiteQueenSide_ = nullptr;
    QCheckBox* blackKingSide_ = nullptr;
    QCheckBox* blackQueenSide_ = nullptr;
    QComboBox* epSquareBox_ = nullptr;
    QLineEdit* fenEdit_ = nullptr;
    QLabel* validationLabel_ = nullptr;

    std::array<tempo::core::Piece, 64> pieces_{};
    std::optional<tempo::core::Piece> selectedPiece_;
    std::optional<tempo::core::Board> currentBoard_;
};

}  // namespace tempo::gui
