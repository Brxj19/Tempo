#include "gui/dialogs/preferences_dialog.hpp"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QVBoxLayout>

#include "core/board.hpp"
#include "core/variant.hpp"
#include "gui/board/asset_search.hpp"
#include "gui/board/board_theme_registry.hpp"
#include "gui/board/board_widget.hpp"
#include "gui/board/piece_set_registry.hpp"

namespace tempo::gui {
namespace {

tempo::core::Board previewBoardPosition() {
    const auto board = tempo::core::Board::fromFen("r2q1rk1/ppp2ppp/2n2n2/3pp3/2BPP3/2P2N2/PP1N1PPP/R1BQ1RK1 w - - 0 8");
    return board.hasValue() ? board.value() : tempo::core::standardRules().initialBoard();
}

tempo::core::Move previewLastMove() {
    tempo::core::Move move;
    move.from = tempo::core::Square::E7;
    move.to = tempo::core::Square::E5;
    move.type = tempo::core::MoveType::Quiet;
    return move;
}

QListWidget* createIconList(QWidget* parent) {
    auto* listWidget = new QListWidget(parent);
    listWidget->setViewMode(QListView::IconMode);
    listWidget->setFlow(QListView::LeftToRight);
    listWidget->setWrapping(true);
    listWidget->setResizeMode(QListView::Adjust);
    listWidget->setMovement(QListView::Static);
    listWidget->setIconSize(QSize(96, 96));
    listWidget->setGridSize(QSize(116, 124));
    listWidget->setUniformItemSizes(true);
    return listWidget;
}

}  // namespace

PreferencesDialog::PreferencesDialog(const GuiPreferences& preferences, QWidget* parent)
    : QDialog(parent),
      initialPreferences_(preferences) {
    setWindowTitle("Preferences");
    resize(980, 700);

    auto* rootLayout = new QVBoxLayout(this);
    auto* tabs = new QTabWidget(this);
    rootLayout->addWidget(tabs, 1);

    auto* displayPage = new QWidget(this);
    auto* displayLayout = new QFormLayout(displayPage);
    appThemeBox_ = new QComboBox(displayPage);
    appThemeBox_->addItems({"Light", "Dark"});
    appThemeBox_->setCurrentIndex(preferences.appTheme == AppTheme::Dark ? 1 : 0);
    displayLayout->addRow("App Theme", appThemeBox_);
    tabs->addTab(displayPage, "Display");

    auto* boardPage = new QWidget(this);
    auto* boardLayout = new QHBoxLayout(boardPage);

    auto* selectorsLayout = new QVBoxLayout;
    auto* assetPathLayout = new QHBoxLayout;
    assetRootEdit_ = new QLineEdit(preferences.assetRoot, boardPage);
    auto* browseButton = new QPushButton("Browse…", boardPage);
    auto* clearButton = new QPushButton("Clear", boardPage);
    assetPathLayout->addWidget(new QLabel("External Asset Root", boardPage));
    assetPathLayout->addWidget(assetRootEdit_, 1);
    assetPathLayout->addWidget(browseButton);
    assetPathLayout->addWidget(clearButton);
    selectorsLayout->addLayout(assetPathLayout);

    selectorsLayout->addWidget(new QLabel("Piece Sets", boardPage));
    pieceSetList_ = createIconList(boardPage);
    selectorsLayout->addWidget(pieceSetList_, 1);

    selectorsLayout->addWidget(new QLabel("Board Themes", boardPage));
    boardThemeList_ = createIconList(boardPage);
    selectorsLayout->addWidget(boardThemeList_, 1);

    boardLayout->addLayout(selectorsLayout, 2);

    auto* previewGroup = new QGroupBox("Live Preview", boardPage);
    auto* previewLayout = new QVBoxLayout(previewGroup);
    previewBoard_ = new BoardWidget(previewGroup);
    previewBoard_->setBoard(previewBoardPosition());
    previewBoard_->setLegalMoves(previewBoardPosition().legalMoves());
    previewBoard_->setLastMove(previewLastMove());
    previewBoard_->setInteractive(false);
    previewBoard_->setMinimumSize(360, 360);
    previewLayout->addWidget(previewBoard_, 1);
    previewLayout->addWidget(new QLabel("Selections update this preview immediately; OK saves, Cancel discards.", previewGroup));
    boardLayout->addWidget(previewGroup, 1);

    tabs->addTab(boardPage, "Board && Pieces");

    auto* clockPage = new QWidget(this);
    auto* clockLayout = new QFormLayout(clockPage);
    baseMinutesSpin_ = new QSpinBox(clockPage);
    baseMinutesSpin_->setRange(0, 180);
    baseMinutesSpin_->setValue(preferences.defaultBaseMinutes);

    incrementSecondsSpin_ = new QSpinBox(clockPage);
    incrementSecondsSpin_->setRange(0, 60);
    incrementSecondsSpin_->setValue(preferences.defaultIncrementSeconds);

    lowTimeWarningSpin_ = new QSpinBox(clockPage);
    lowTimeWarningSpin_->setRange(1, 60);
    lowTimeWarningSpin_->setValue(preferences.lowTimeWarningSeconds);

    clockLayout->addRow("Default Base (min)", baseMinutesSpin_);
    clockLayout->addRow("Default Increment (sec)", incrementSecondsSpin_);
    clockLayout->addRow("Low-Time Warning (sec)", lowTimeWarningSpin_);
    tabs->addTab(clockPage, "Clock");

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &PreferencesDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &PreferencesDialog::reject);
    rootLayout->addWidget(buttons);

    connect(browseButton, &QPushButton::clicked, this, [this]() {
        const QString directory = QFileDialog::getExistingDirectory(this, "Select Asset Root", assetRootEdit_->text());
        if (!directory.isEmpty()) {
            assetRootEdit_->setText(directory);
            rebuildAssetLists();
        }
    });
    connect(clearButton, &QPushButton::clicked, this, [this]() {
        assetRootEdit_->clear();
        rebuildAssetLists();
    });
    connect(assetRootEdit_, &QLineEdit::editingFinished, this, &PreferencesDialog::rebuildAssetLists);
    connect(pieceSetList_, &QListWidget::currentItemChanged, this, [this]() { updatePreview(); });
    connect(boardThemeList_, &QListWidget::currentItemChanged, this, [this]() { updatePreview(); });

    rebuildAssetLists();
}

GuiPreferences PreferencesDialog::preferences() const {
    GuiPreferences updated = initialPreferences_;
    updated.appTheme = appThemeBox_->currentIndex() == 1 ? AppTheme::Dark : AppTheme::Light;
    if (const QListWidgetItem* current = boardThemeList_->currentItem(); current != nullptr) {
        updated.boardTheme = current->data(Qt::UserRole).toString();
    }
    if (const QListWidgetItem* current = pieceSetList_->currentItem(); current != nullptr) {
        updated.pieceSet = current->data(Qt::UserRole).toString();
    }
    updated.assetRoot = normalizeAssetRoot(assetRootEdit_->text());
    updated.defaultBaseMinutes = baseMinutesSpin_->value();
    updated.defaultIncrementSeconds = incrementSecondsSpin_->value();
    updated.lowTimeWarningSeconds = lowTimeWarningSpin_->value();
    return updated;
}

void PreferencesDialog::rebuildAssetLists() {
    const QString selectedPieceSet =
        pieceSetList_->currentItem() != nullptr ? pieceSetList_->currentItem()->data(Qt::UserRole).toString() : initialPreferences_.pieceSet;
    const QString selectedBoardTheme =
        boardThemeList_->currentItem() != nullptr ? boardThemeList_->currentItem()->data(Qt::UserRole).toString() : initialPreferences_.boardTheme;
    const QString assetRoot = normalizeAssetRoot(assetRootEdit_->text());

    pieceSetList_->clear();
    for (const PieceSet& pieceSet : discoverPieceSets(assetRoot)) {
        auto* item = new QListWidgetItem(pieceSetThumbnail(pieceSet), pieceSet.displayName, pieceSetList_);
        item->setData(Qt::UserRole, pieceSet.id);
        item->setToolTip(pieceSet.directoryPath);
    }

    boardThemeList_->clear();
    for (const BoardThemeDefinition& boardTheme : discoverBoardThemes(assetRoot)) {
        auto* item = new QListWidgetItem(boardThemeThumbnail(boardTheme), boardTheme.displayName, boardThemeList_);
        item->setData(Qt::UserRole, boardTheme.id);
        item->setToolTip(boardTheme.texturePath.isEmpty() ? boardTheme.displayName : boardTheme.texturePath);
    }

    selectItemById(pieceSetList_, resolvePieceSetId(selectedPieceSet, assetRoot));
    selectItemById(boardThemeList_, resolveBoardThemeId(selectedBoardTheme, assetRoot));
    updatePreview();
}

void PreferencesDialog::updatePreview() {
    const QString assetRoot = normalizeAssetRoot(assetRootEdit_->text());
    previewBoard_->setAssetRoot(assetRoot);
    if (const QListWidgetItem* pieceSetItem = pieceSetList_->currentItem(); pieceSetItem != nullptr) {
        previewBoard_->setPieceSet(pieceSetItem->data(Qt::UserRole).toString());
    }
    if (const QListWidgetItem* boardThemeItem = boardThemeList_->currentItem(); boardThemeItem != nullptr) {
        previewBoard_->setBoardTheme(boardThemeItem->data(Qt::UserRole).toString());
    }
}

void PreferencesDialog::selectItemById(QListWidget* listWidget, const QString& id) {
    for (int row = 0; row < listWidget->count(); ++row) {
        QListWidgetItem* item = listWidget->item(row);
        if (item->data(Qt::UserRole).toString() == id) {
            listWidget->setCurrentItem(item);
            return;
        }
    }

    if (listWidget->count() > 0) {
        listWidget->setCurrentRow(0);
    }
}

}  // namespace tempo::gui
