#include "gui/dialogs/position_editor_dialog.hpp"

#include <vector>

#include <QAbstractButton>
#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSizePolicy>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>

#include <QtSvg/QSvgRenderer>

#include "gui/board/board_widget.hpp"
#include "gui/board/piece_set_registry.hpp"
#include "gui/dialogs/dialog_chrome.hpp"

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

QIcon iconForPiece(
    const QString& assetRoot,
    const QString& pieceSetId,
    tempo::core::Piece piece,
    const QSize& size = QSize(44, 44)) {
    const auto pieceSet = loadPieceSet(pieceSetId, assetRoot);
    if (!pieceSet.has_value()) {
        return {};
    }

    const QString path = pieceAssetPath(*pieceSet, piece);
    QSvgRenderer renderer(path);
    if (!renderer.isValid()) {
        return {};
    }

    const qreal ratio = qApp->devicePixelRatio();
    QPixmap pixmap(size * ratio);
    pixmap.setDevicePixelRatio(ratio);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    renderer.render(&painter, QRectF(QPointF(0, 0), QSizeF(size)));
    return QIcon(pixmap);
}

std::vector<tempo::core::Piece> palettePieces() {
    return {
        {tempo::core::PieceType::King, tempo::core::Color::White},
        {tempo::core::PieceType::Queen, tempo::core::Color::White},
        {tempo::core::PieceType::Rook, tempo::core::Color::White},
        {tempo::core::PieceType::Bishop, tempo::core::Color::White},
        {tempo::core::PieceType::Knight, tempo::core::Color::White},
        {tempo::core::PieceType::Pawn, tempo::core::Color::White},
        {tempo::core::PieceType::King, tempo::core::Color::Black},
        {tempo::core::PieceType::Queen, tempo::core::Color::Black},
        {tempo::core::PieceType::Rook, tempo::core::Color::Black},
        {tempo::core::PieceType::Bishop, tempo::core::Color::Black},
        {tempo::core::PieceType::Knight, tempo::core::Color::Black},
        {tempo::core::PieceType::Pawn, tempo::core::Color::Black},
    };
}

}  // namespace

PositionEditorDialog::PositionEditorDialog(
    const tempo::core::Board& initialBoard,
    const GuiPreferences& preferences,
    QWidget* parent)
    : QDialog(parent) {
    setWindowTitle("Position Editor");

    auto* outer = new QVBoxLayout(this);
    auto* root = new QHBoxLayout;
    root->setSpacing(16);
    outer->addLayout(root, 1);

    auto* boardColumn = new QWidget(this);
    auto* boardColumnLayout = new QVBoxLayout(boardColumn);
    boardColumnLayout->setContentsMargins(0, 0, 0, 0);
    boardColumnLayout->setSpacing(10);

    auto* paletteWrapper = new QWidget(boardColumn);
    paletteWrapper->setProperty("tempoRole", "palette");
    auto* paletteLayout = new QGridLayout(paletteWrapper);
    paletteLayout->setContentsMargins(10, 8, 10, 8);
    paletteLayout->setHorizontalSpacing(6);
    paletteLayout->setVerticalSpacing(6);
    pieceButtonGroup_ = new QButtonGroup(this);
    pieceButtonGroup_->setExclusive(false);

    int pieceIndex = 0;
    const QString resolvedPieceSet = resolvePieceSetId(preferences.pieceSet, preferences.assetRoot);
    for (const tempo::core::Piece piece : palettePieces()) {
        auto* button = new QToolButton(paletteWrapper);
        button->setCheckable(true);
        button->setAutoRaise(false);
        button->setIcon(iconForPiece(preferences.assetRoot, resolvedPieceSet, piece));
        button->setIconSize(QSize(38, 38));
        button->setToolButtonStyle(Qt::ToolButtonIconOnly);
        button->setToolTip(pieceLabel(piece));
        button->setAccessibleName(QStringLiteral("Place %1").arg(pieceLabel(piece)));
        pieceButtonGroup_->addButton(button, pieceIndex);
        paletteLayout->addWidget(button, pieceIndex / 6, pieceIndex % 6);
        ++pieceIndex;
    }
    auto* clearButton = new QPushButton("Erase", paletteWrapper);
    clearButton->setToolTip("A click on a square takes its piece away.");
    paletteLayout->addWidget(clearButton, 2, 0, 1, 6);
    boardColumnLayout->addWidget(paletteWrapper, 0, Qt::AlignHCenter);

    boardWidget_ = new BoardWidget(this);
    boardWidget_->setAssetRoot(preferences.assetRoot);
    boardWidget_->setPieceSet(resolvedPieceSet);
    boardWidget_->setBoardTheme(preferences.boardTheme);
    boardWidget_->setInteractionMode(BoardWidget::InteractionMode::Edit);
    boardWidget_->setInteractive(true);
    boardWidget_->setBoardFlipped(preferences.boardFlipped);
    boardColumnLayout->addWidget(boardWidget_, 1);

    fenEdit_ = new QLineEdit(this);
    fenEdit_->setMinimumWidth(420);
    fenEdit_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto* applyFenButton = new QPushButton("Apply FEN", this);
    auto* fenRow = new QHBoxLayout;
    fenRow->setContentsMargins(0, 0, 0, 0);
    fenRow->setSpacing(8);
    fenRow->addWidget(new QLabel("FEN", this));
    fenRow->addWidget(fenEdit_, 1);
    fenRow->addWidget(applyFenButton);
    boardColumnLayout->addLayout(fenRow);

    validationLabel_ = new QLabel(this);
    validationLabel_->setWordWrap(true);
    validationLabel_->setProperty("tempoRole", "success");
    boardColumnLayout->addWidget(validationLabel_);
    root->addWidget(boardColumn, 1);

    auto* controlsWidget = new QWidget(this);
    auto* controls = new QVBoxLayout(controlsWidget);
    controls->setContentsMargins(0, 0, 0, 0);
    auto* form = new QFormLayout;
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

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

    form->addRow("To move", sideToMoveBox_);
    form->addRow("Variant", variantBox_);
    form->addRow("Castling", whiteKingSide_);
    form->addRow("", whiteQueenSide_);
    form->addRow("", blackKingSide_);
    form->addRow("", blackQueenSide_);
    form->addRow("En Passant", epSquareBox_);
    controls->addLayout(form);
    controls->addStretch(1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    outer->addWidget(buttons);
    root->addWidget(controlsWidget);

    connect(buttons, &QDialogButtonBox::accepted, this, &PositionEditorDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &PositionEditorDialog::reject);
    connect(pieceButtonGroup_, &QButtonGroup::idClicked, this, [this](int id) {
        QAbstractButton* clicked = pieceButtonGroup_->button(id);
        for (QAbstractButton* button : pieceButtonGroup_->buttons()) {
            if (button != clicked) {
                button->setChecked(false);
            }
        }
        if (clicked == nullptr || !clicked->isChecked()) {
            setSelectedPiece(std::nullopt);
            return;
        }
        setSelectedPiece(palettePieces()[static_cast<std::size_t>(id)]);
    });
    connect(clearButton, &QPushButton::clicked, this, [this]() {
        for (QAbstractButton* button : pieceButtonGroup_->buttons()) {
            button->setChecked(false);
        }
        setSelectedPiece(std::nullopt);
    });
    connect(boardWidget_, &BoardWidget::squareActivated, this, [this](tempo::core::Square square) {
        pieces_[static_cast<std::size_t>(tempo::core::squareIndex(square))] = selectedPiece_.value_or(tempo::core::Piece{});
        updateFenPreview();
    });
    connect(applyFenButton, &QPushButton::clicked, this, [this]() {
        auto board = tempo::core::Board::fromFen(fenEdit_->text().toStdString());
        if (!board.hasValue()) {
            validationLabel_->setText("Invalid FEN");
            validationLabel_->setProperty("tempoRole", "danger");
            validationLabel_->style()->unpolish(validationLabel_);
            validationLabel_->style()->polish(validationLabel_);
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
    polishDialogControls(this);
    fitDialogToScreen(this, QSize(860, 740));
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

void PositionEditorDialog::setSelectedPiece(std::optional<tempo::core::Piece> piece) {
    selectedPiece_ = piece;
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
        validationLabel_->setProperty("tempoRole", "danger");
        validationLabel_->style()->unpolish(validationLabel_);
        validationLabel_->style()->polish(validationLabel_);
        currentBoard_.reset();
        return;
    }

    validationLabel_->setText("Position is valid");
    validationLabel_->setProperty("tempoRole", "success");
    validationLabel_->style()->unpolish(validationLabel_);
    validationLabel_->style()->polish(validationLabel_);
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
