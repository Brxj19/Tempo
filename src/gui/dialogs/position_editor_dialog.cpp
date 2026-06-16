#include "gui/dialogs/position_editor_dialog.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

#include "gui/board/board_widget.hpp"

namespace tempo::gui {
namespace {

QString pieceLabel(tempo::core::Piece piece) {
    if (piece.isNone()) {
        return "Empty";
    }

    const QString color = piece.color == tempo::core::Color::White ? "White " : "Black ";
    switch (piece.type) {
    case tempo::core::PieceType::Pawn: return color + "Pawn";
    case tempo::core::PieceType::Knight: return color + "Knight";
    case tempo::core::PieceType::Bishop: return color + "Bishop";
    case tempo::core::PieceType::Rook: return color + "Rook";
    case tempo::core::PieceType::Queen: return color + "Queen";
    case tempo::core::PieceType::King: return color + "King";
    case tempo::core::PieceType::None: break;
    }
    return "Empty";
}

tempo::core::Piece pieceFromIndex(int index) {
    if (index <= 0) {
        return {};
    }

    const tempo::core::Color color = index <= 6 ? tempo::core::Color::White : tempo::core::Color::Black;
    const int offset = index <= 6 ? index : index - 6;
    return tempo::core::Piece{static_cast<tempo::core::PieceType>(offset), color};
}

}  // namespace

PositionEditorDialog::PositionEditorDialog(const tempo::core::Board& initialBoard, QWidget* parent)
    : QDialog(parent) {
    setWindowTitle("Position Editor");

    auto* root = new QHBoxLayout(this);
    boardWidget_ = new BoardWidget(this);
    boardWidget_->setInteractionMode(BoardWidget::InteractionMode::Edit);
    boardWidget_->setInteractive(true);
    root->addWidget(boardWidget_, 1);

    auto* controls = new QVBoxLayout;
    auto* form = new QFormLayout;

    pieceBox_ = new QComboBox(this);
    pieceBox_->addItem("Empty");
    for (int index = 1; index <= 12; ++index) {
        pieceBox_->addItem(pieceLabel(pieceFromIndex(index)));
    }

    sideToMoveBox_ = new QComboBox(this);
    sideToMoveBox_->addItems({"White", "Black"});

    variantBox_ = new QComboBox(this);
    variantBox_->addItems({"Standard", "Chess960"});

    whiteKingSide_ = new QCheckBox("White O-O", this);
    whiteQueenSide_ = new QCheckBox("White O-O-O", this);
    blackKingSide_ = new QCheckBox("Black O-O", this);
    blackQueenSide_ = new QCheckBox("Black O-O-O", this);

    epSquareBox_ = new QComboBox(this);
    epSquareBox_->addItem("-");
    for (int rank = 1; rank <= 8; ++rank) {
        for (char file = 'a'; file <= 'h'; ++file) {
            epSquareBox_->addItem(QString("%1%2").arg(file).arg(rank));
        }
    }

    fenEdit_ = new QLineEdit(this);
    auto* applyFenButton = new QPushButton("Apply FEN", this);
    validationLabel_ = new QLabel(this);
    validationLabel_->setWordWrap(true);

    form->addRow("Piece", pieceBox_);
    form->addRow("Side to Move", sideToMoveBox_);
    form->addRow("Variant", variantBox_);
    form->addRow("", whiteKingSide_);
    form->addRow("", whiteQueenSide_);
    form->addRow("", blackKingSide_);
    form->addRow("", blackQueenSide_);
    form->addRow("En Passant", epSquareBox_);
    form->addRow("FEN", fenEdit_);
    form->addRow("", applyFenButton);
    form->addRow("Validation", validationLabel_);
    controls->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    controls->addWidget(buttons);
    root->addLayout(controls);

    connect(buttons, &QDialogButtonBox::accepted, this, &PositionEditorDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &PositionEditorDialog::reject);
    connect(boardWidget_, &BoardWidget::squareActivated, this, [this](tempo::core::Square square) {
        pieces_[static_cast<std::size_t>(tempo::core::squareIndex(square))] = pieceFromIndex(pieceBox_->currentIndex());
        updateFenPreview();
    });
    connect(applyFenButton, &QPushButton::clicked, this, [this]() {
        auto board = tempo::core::Board::fromFen(fenEdit_->text().toStdString());
        if (!board.hasValue()) {
            validationLabel_->setText("Invalid FEN");
            return;
        }
        setFromBoard(board.value());
    });

    auto refresh = [this]() { updateFenPreview(); };
    connect(sideToMoveBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, refresh);
    connect(variantBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, refresh);
    connect(whiteKingSide_, &QCheckBox::toggled, this, refresh);
    connect(whiteQueenSide_, &QCheckBox::toggled, this, refresh);
    connect(blackKingSide_, &QCheckBox::toggled, this, refresh);
    connect(blackQueenSide_, &QCheckBox::toggled, this, refresh);
    connect(epSquareBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, refresh);

    setFromBoard(initialBoard);
}

tempo::core::Expected<tempo::match::StartPosition, QString> PositionEditorDialog::startPosition() const {
    if (!currentBoard_.has_value()) {
        return QStringLiteral("Position is invalid");
    }

    tempo::match::StartPosition start;
    start.board = *currentBoard_;
    start.openingSource = "Position Editor";
    return start;
}

void PositionEditorDialog::accept() {
    const auto start = startPosition();
    if (!start.hasValue()) {
        QMessageBox::warning(this, "Invalid Position", start.error());
        return;
    }
    QDialog::accept();
}

void PositionEditorDialog::setFromBoard(const tempo::core::Board& board) {
    for (int index = 0; index < 64; ++index) {
        pieces_[static_cast<std::size_t>(index)] = board.pieceAt(static_cast<tempo::core::Square>(index));
    }
    sideToMoveBox_->setCurrentIndex(board.sideToMove() == tempo::core::Color::White ? 0 : 1);
    variantBox_->setCurrentIndex(board.isChess960() ? 1 : 0);
    whiteKingSide_->setChecked(tempo::core::hasCastlingRight(board.castlingRights(), tempo::core::CastlingRights::WhiteKingSide));
    whiteQueenSide_->setChecked(tempo::core::hasCastlingRight(board.castlingRights(), tempo::core::CastlingRights::WhiteQueenSide));
    blackKingSide_->setChecked(tempo::core::hasCastlingRight(board.castlingRights(), tempo::core::CastlingRights::BlackKingSide));
    blackQueenSide_->setChecked(tempo::core::hasCastlingRight(board.castlingRights(), tempo::core::CastlingRights::BlackQueenSide));
    if (board.enPassantSquare().has_value()) {
        epSquareBox_->setCurrentText(QString::fromStdString(tempo::core::squareToString(*board.enPassantSquare())));
    } else {
        epSquareBox_->setCurrentIndex(0);
    }
    currentBoard_ = board;
    updateBoardWidget();
    updateFenPreview();
}

void PositionEditorDialog::updateBoardWidget() {
    boardWidget_->setEditPieces(pieces_);
    boardWidget_->setEditSideToMove(sideToMoveBox_->currentIndex() == 0 ? tempo::core::Color::White : tempo::core::Color::Black);
}

void PositionEditorDialog::updateFenPreview() {
    updateBoardWidget();
    QString error;
    const QString fen = buildFenString(&error);
    fenEdit_->setText(fen);

    auto board = tempo::core::Board::fromFen(fen.toStdString());
    if (!error.isEmpty() || !board.hasValue()) {
        validationLabel_->setText(error.isEmpty() ? "Invalid position" : error);
        currentBoard_.reset();
        return;
    }

    validationLabel_->setText("Position is valid");
    currentBoard_ = board.value();
}

QString PositionEditorDialog::buildFenString(QString* errorMessage) const {
    QString fen;
    for (int rank = 7; rank >= 0; --rank) {
        int emptyCount = 0;
        for (int file = 0; file < 8; ++file) {
            const tempo::core::Piece piece = pieces_[static_cast<std::size_t>(rank * 8 + file)];
            if (piece.isNone()) {
                ++emptyCount;
                continue;
            }

            if (emptyCount > 0) {
                fen += QString::number(emptyCount);
                emptyCount = 0;
            }
            fen += QChar(tempo::core::pieceToFenChar(piece));
        }
        if (emptyCount > 0) {
            fen += QString::number(emptyCount);
        }
        if (rank > 0) {
            fen += '/';
        }
    }

    fen += sideToMoveBox_->currentIndex() == 0 ? " w " : " b ";

    QString castling;
    if (variantBox_->currentIndex() == 0) {
        if (whiteKingSide_->isChecked()) castling += 'K';
        if (whiteQueenSide_->isChecked()) castling += 'Q';
        if (blackKingSide_->isChecked()) castling += 'k';
        if (blackQueenSide_->isChecked()) castling += 'q';
    } else {
        auto appendFile = [&](tempo::core::Color color, bool kingSide, bool enabled, bool upper) {
            if (!enabled) {
                return true;
            }
            const auto rookFile = findRookFile(color, kingSide);
            if (!rookFile.has_value()) {
                if (errorMessage != nullptr) {
                    *errorMessage = "Castling rights require a rook on the correct side of the king";
                }
                return false;
            }
            castling += QChar((upper ? 'A' : 'a') + *rookFile);
            return true;
        };

        if (!appendFile(tempo::core::Color::White, true, whiteKingSide_->isChecked(), true) ||
            !appendFile(tempo::core::Color::White, false, whiteQueenSide_->isChecked(), true) ||
            !appendFile(tempo::core::Color::Black, true, blackKingSide_->isChecked(), false) ||
            !appendFile(tempo::core::Color::Black, false, blackQueenSide_->isChecked(), false)) {
            return fen + "- - 0 1";
        }
    }
    fen += castling.isEmpty() ? "-" : castling;

    fen += ' ';
    fen += epSquareBox_->currentText();
    fen += " 0 1";
    return fen;
}

std::optional<int> PositionEditorDialog::findRookFile(
    tempo::core::Color color,
    bool kingSide) const {
    int kingFile = -1;
    int kingRank = -1;
    for (int index = 0; index < 64; ++index) {
        const tempo::core::Piece piece = pieces_[static_cast<std::size_t>(index)];
        if (piece.type == tempo::core::PieceType::King && piece.color == color) {
            kingFile = index % 8;
            kingRank = index / 8;
            break;
        }
    }

    if (kingFile < 0) {
        return std::nullopt;
    }

    std::optional<int> rookFile;
    for (int index = 0; index < 64; ++index) {
        const tempo::core::Piece piece = pieces_[static_cast<std::size_t>(index)];
        if (piece.type != tempo::core::PieceType::Rook || piece.color != color || index / 8 != kingRank) {
            continue;
        }

        const int file = index % 8;
        if (kingSide && file > kingFile && (!rookFile.has_value() || file < *rookFile)) {
            rookFile = file;
        }
        if (!kingSide && file < kingFile && (!rookFile.has_value() || file > *rookFile)) {
            rookFile = file;
        }
    }

    return rookFile;
}

}  // namespace tempo::gui
