#include "gui/dialogs/preferences_dialog.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "core/board.hpp"
#include "core/variant.hpp"
#include "gui/board/asset_search.hpp"
#include "gui/board/board_theme_registry.hpp"
#include "gui/board/board_widget.hpp"
#include "gui/board/piece_set_registry.hpp"
#include "gui/dialogs/dialog_chrome.hpp"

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

QStringList discoverSoundSets(const QString& assetRoot) {
    QStringList soundSets;
    for (const QString& root : runtimeAssetRoots(assetRoot)) {
        const QDir soundDir(QDir(root).filePath(QStringLiteral("sound")));
        if (!soundDir.exists()) {
            continue;
        }
        const QFileInfoList directories = soundDir.entryInfoList(
            QDir::Dirs | QDir::NoDotAndDotDot,
            QDir::Name | QDir::IgnoreCase);
        for (const QFileInfo& info : directories) {
            if (!soundSets.contains(info.fileName())) {
                soundSets.push_back(info.fileName());
            }
        }
    }
    if (!soundSets.contains(QStringLiteral("standard"))) {
        soundSets.push_front(QStringLiteral("standard"));
    }
    return soundSets;
}

}  // namespace

PreferencesDialog::PreferencesDialog(const GuiPreferences& preferences, QWidget* parent)
    : QDialog(parent),
      initialPreferences_(preferences) {
    setWindowTitle("Preferences");
    setAccessibleName(QStringLiteral("Preferences dialog"));
    setAccessibleDescription(QStringLiteral("Adjust application, board, clock, and sound preferences with a live board preview."));

    auto* rootLayout = new QVBoxLayout(this);
    auto* bodyLayout = new QHBoxLayout;
    rootLayout->addLayout(bodyLayout, 1);

    categoryList_ = new QListWidget(this);
    categoryList_->setObjectName("preferences_categories");
    categoryList_->setProperty("tempoRole", "sidebar");
    categoryList_->setFixedWidth(160);
    categoryList_->addItems({"Display", "Board && Pieces", "Clock", "Sound"});
    categoryList_->setAccessibleName(QStringLiteral("Preference categories"));
    bodyLayout->addWidget(categoryList_);

    pageStack_ = new QStackedWidget(this);
    bodyLayout->addWidget(pageStack_, 1);

    auto* displayPage = new QWidget(this);
    auto* displayLayout = new QFormLayout(displayPage);
    appThemeBox_ = new QComboBox(displayPage);
    appThemeBox_->addItems({"Follow System", "Light", "Dark"});
    appThemeBox_->setCurrentIndex(
        preferences.appTheme == AppTheme::FollowSystem ? 0 :
        preferences.appTheme == AppTheme::Light ? 1 : 2);
    displayLayout->addRow("App Theme", appThemeBox_);
    appThemeBox_->setAccessibleName(QStringLiteral("Application theme"));
    pageStack_->addWidget(displayPage);

    auto* boardPage = new QWidget(this);
    auto* boardLayout = new QHBoxLayout(boardPage);

    auto* selectorsLayout = new QVBoxLayout;
    auto* assetPathLayout = new QHBoxLayout;
    assetRootEdit_ = new QLineEdit(preferences.assetRoot, boardPage);
    assetRootEdit_->setAccessibleName(QStringLiteral("External asset root"));
    auto* browseButton = new QPushButton("Browse…", boardPage);
    auto* clearButton = new QPushButton("Clear", boardPage);
    assetPathLayout->addWidget(new QLabel("External Asset Root", boardPage));
    assetPathLayout->addWidget(assetRootEdit_, 1);
    assetPathLayout->addWidget(browseButton);
    assetPathLayout->addWidget(clearButton);
    selectorsLayout->addLayout(assetPathLayout);

    selectorsLayout->addWidget(new QLabel("Piece Sets", boardPage));
    pieceSetList_ = createIconList(boardPage);
    pieceSetList_->setAccessibleName(QStringLiteral("Piece set picker"));
    selectorsLayout->addWidget(pieceSetList_, 1);

    selectorsLayout->addWidget(new QLabel("Board Themes", boardPage));
    boardThemeList_ = createIconList(boardPage);
    boardThemeList_->setAccessibleName(QStringLiteral("Board theme picker"));
    selectorsLayout->addWidget(boardThemeList_, 1);
    boardLayout->addLayout(selectorsLayout, 2);

    auto* previewGroup = new QGroupBox("Live Preview", boardPage);
    auto* previewLayout = new QVBoxLayout(previewGroup);
    previewBoard_ = new BoardWidget(previewGroup);
    previewBoard_->setBoard(previewBoardPosition());
    previewBoard_->setLegalMoves(previewBoardPosition().legalMoves());
    previewBoard_->setLastMove(previewLastMove());
    previewBoard_->setInteractive(false);
    previewBoard_->setMinimumSize(280, 280);
    previewBoard_->setAccessibleName(QStringLiteral("Preferences preview board"));
    previewLayout->addWidget(previewBoard_, 1);

    auto* previewOptions = new QFormLayout;
    showCoordinatesCheck_ = new QCheckBox("Show Coordinates", previewGroup);
    showCoordinatesCheck_->setChecked(preferences.showCoordinates);
    showMoveHintsCheck_ = new QCheckBox("Show Move Hints", previewGroup);
    showMoveHintsCheck_->setChecked(preferences.showMoveHints);
    showHighlightsCheck_ = new QCheckBox("Show Highlights", previewGroup);
    showHighlightsCheck_->setChecked(preferences.showSquareHighlights);
    highContrastCheck_ = new QCheckBox("High Contrast Board", previewGroup);
    highContrastCheck_->setChecked(preferences.highContrastBoard);
    animateMovesCheck_ = new QCheckBox("Animate Moves", previewGroup);
    animateMovesCheck_->setChecked(preferences.animateMoves);
    boardScaleSlider_ = new QSlider(Qt::Horizontal, previewGroup);
    boardScaleSlider_->setRange(72, 100);
    boardScaleSlider_->setValue(preferences.boardScalePercent);
    boardScaleSlider_->setTickPosition(QSlider::TicksBelow);
    boardScaleSlider_->setTickInterval(4);
    boardScaleSpin_ = new QSpinBox(previewGroup);
    boardScaleSpin_->setRange(72, 100);
    boardScaleSpin_->setSuffix("%");
    boardScaleSpin_->setValue(preferences.boardScalePercent);
    auto* boardScaleRow = new QWidget(previewGroup);
    auto* boardScaleLayout = new QHBoxLayout(boardScaleRow);
    boardScaleLayout->setContentsMargins(0, 0, 0, 0);
    boardScaleLayout->addWidget(boardScaleSlider_, 1);
    boardScaleLayout->addWidget(boardScaleSpin_);
    previewOptions->addRow(showCoordinatesCheck_);
    previewOptions->addRow(showMoveHintsCheck_);
    previewOptions->addRow(showHighlightsCheck_);
    previewOptions->addRow(highContrastCheck_);
    previewOptions->addRow(animateMovesCheck_);
    previewOptions->addRow("Board Size", boardScaleRow);
    previewLayout->addLayout(previewOptions);
    previewLayout->addWidget(new QLabel(
        "Theme, piece set, board theme, coordinates, hints, highlights, contrast, and animation all update instantly here.",
        previewGroup));
    boardLayout->addWidget(previewGroup, 1);
    pageStack_->addWidget(boardPage);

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
    pageStack_->addWidget(clockPage);

    auto* soundPage = new QWidget(this);
    auto* soundLayout = new QFormLayout(soundPage);
    soundEnabledCheck_ = new QCheckBox("Enable Sounds", soundPage);
    soundEnabledCheck_->setChecked(preferences.soundsEnabled);
    soundMutedCheck_ = new QCheckBox("Mute", soundPage);
    soundMutedCheck_->setChecked(preferences.soundsMuted);
    soundSetBox_ = new QComboBox(soundPage);
    soundVolumeSpin_ = new QSpinBox(soundPage);
    soundVolumeSpin_->setRange(0, 100);
    soundVolumeSpin_->setValue(preferences.soundVolume);
    soundLayout->addRow(soundEnabledCheck_);
    soundLayout->addRow(soundMutedCheck_);
    soundLayout->addRow("Sound Set", soundSetBox_);
    soundLayout->addRow("Volume", soundVolumeSpin_);
    auto* soundNote = new QLabel(
        "Tempo uses the bundled sound sets when playback support is available. If this build cannot play audio, these settings still persist and the app stays silent instead of failing.",
        soundPage);
    soundNote->setWordWrap(true);
    soundNote->setProperty("tempoRole", "secondary");
    soundLayout->addRow(soundNote);
    pageStack_->addWidget(soundPage);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &PreferencesDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &PreferencesDialog::reject);
    rootLayout->addWidget(buttons);

    connect(categoryList_, &QListWidget::currentRowChanged, pageStack_, &QStackedWidget::setCurrentIndex);
    connect(browseButton, &QPushButton::clicked, this, [this]() {
        const QString directory = QFileDialog::getExistingDirectory(this, "Select Asset Root", assetRootEdit_->text());
        if (!directory.isEmpty()) {
            assetRootEdit_->setText(directory);
            rebuildAssetLists();
            emitLivePreferences();
        }
    });
    connect(clearButton, &QPushButton::clicked, this, [this]() {
        assetRootEdit_->clear();
        rebuildAssetLists();
        emitLivePreferences();
    });
    connect(assetRootEdit_, &QLineEdit::editingFinished, this, [this]() {
        rebuildAssetLists();
        emitLivePreferences();
    });

    const auto connectLive = [this](QObject* object, const char* signal) {
        connect(object, signal, this, SLOT(emitLivePreferences()));
    };
    Q_UNUSED(connectLive);

    connect(appThemeBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PreferencesDialog::emitLivePreferences);
    connect(pieceSetList_, &QListWidget::currentItemChanged, this, [this]() { updatePreview(); emitLivePreferences(); });
    connect(boardThemeList_, &QListWidget::currentItemChanged, this, [this]() { updatePreview(); emitLivePreferences(); });
    connect(showCoordinatesCheck_, &QCheckBox::toggled, this, [this]() { updatePreview(); emitLivePreferences(); });
    connect(showMoveHintsCheck_, &QCheckBox::toggled, this, [this]() { updatePreview(); emitLivePreferences(); });
    connect(showHighlightsCheck_, &QCheckBox::toggled, this, [this]() { updatePreview(); emitLivePreferences(); });
    connect(highContrastCheck_, &QCheckBox::toggled, this, [this]() { updatePreview(); emitLivePreferences(); });
    connect(animateMovesCheck_, &QCheckBox::toggled, this, [this]() { updatePreview(); emitLivePreferences(); });
    connect(boardScaleSlider_, &QSlider::valueChanged, boardScaleSpin_, &QSpinBox::setValue);
    connect(boardScaleSpin_, QOverload<int>::of(&QSpinBox::valueChanged), boardScaleSlider_, &QSlider::setValue);
    connect(boardScaleSlider_, &QSlider::valueChanged, this, [this]() { updatePreview(); emitLivePreferences(); });
    connect(baseMinutesSpin_, QOverload<int>::of(&QSpinBox::valueChanged), this, &PreferencesDialog::emitLivePreferences);
    connect(incrementSecondsSpin_, QOverload<int>::of(&QSpinBox::valueChanged), this, &PreferencesDialog::emitLivePreferences);
    connect(lowTimeWarningSpin_, QOverload<int>::of(&QSpinBox::valueChanged), this, &PreferencesDialog::emitLivePreferences);
    connect(soundEnabledCheck_, &QCheckBox::toggled, this, &PreferencesDialog::emitLivePreferences);
    connect(soundMutedCheck_, &QCheckBox::toggled, this, &PreferencesDialog::emitLivePreferences);
    connect(soundSetBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &PreferencesDialog::emitLivePreferences);
    connect(soundVolumeSpin_, QOverload<int>::of(&QSpinBox::valueChanged), this, &PreferencesDialog::emitLivePreferences);
    connect(soundEnabledCheck_, &QCheckBox::toggled, this, [this](bool enabled) {
        soundMutedCheck_->setEnabled(enabled);
        soundSetBox_->setEnabled(enabled);
        soundVolumeSpin_->setEnabled(enabled);
    });
    soundMutedCheck_->setEnabled(soundEnabledCheck_->isChecked());
    soundSetBox_->setEnabled(soundEnabledCheck_->isChecked());
    soundVolumeSpin_->setEnabled(soundEnabledCheck_->isChecked());

    categoryList_->setCurrentRow(0);
    rebuildAssetLists();
    polishDialogControls(this);
    fitDialogToScreen(this, QSize(1120, 760));

    QWidget::setTabOrder(categoryList_, appThemeBox_);
    QWidget::setTabOrder(appThemeBox_, assetRootEdit_);
    QWidget::setTabOrder(assetRootEdit_, pieceSetList_);
    QWidget::setTabOrder(pieceSetList_, boardThemeList_);
    QWidget::setTabOrder(boardThemeList_, showCoordinatesCheck_);
    QWidget::setTabOrder(showCoordinatesCheck_, showMoveHintsCheck_);
    QWidget::setTabOrder(showMoveHintsCheck_, showHighlightsCheck_);
    QWidget::setTabOrder(showHighlightsCheck_, highContrastCheck_);
    QWidget::setTabOrder(highContrastCheck_, animateMovesCheck_);
    QWidget::setTabOrder(animateMovesCheck_, boardScaleSlider_);
    QWidget::setTabOrder(boardScaleSlider_, baseMinutesSpin_);
    QWidget::setTabOrder(baseMinutesSpin_, incrementSecondsSpin_);
    QWidget::setTabOrder(incrementSecondsSpin_, lowTimeWarningSpin_);
    QWidget::setTabOrder(lowTimeWarningSpin_, soundEnabledCheck_);
    QWidget::setTabOrder(soundEnabledCheck_, soundMutedCheck_);
    QWidget::setTabOrder(soundMutedCheck_, soundSetBox_);
    QWidget::setTabOrder(soundSetBox_, soundVolumeSpin_);
}

GuiPreferences PreferencesDialog::preferences() const {
    return currentPreferences();
}

GuiPreferences PreferencesDialog::currentPreferences() const {
    GuiPreferences updated = initialPreferences_;
    switch (appThemeBox_->currentIndex()) {
    case 1:
        updated.appTheme = AppTheme::Light;
        break;
    case 2:
        updated.appTheme = AppTheme::Dark;
        break;
    default:
        updated.appTheme = AppTheme::FollowSystem;
        break;
    }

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
    updated.showCoordinates = showCoordinatesCheck_->isChecked();
    updated.showMoveHints = showMoveHintsCheck_->isChecked();
    updated.showSquareHighlights = showHighlightsCheck_->isChecked();
    updated.highContrastBoard = highContrastCheck_->isChecked();
    updated.animateMoves = animateMovesCheck_->isChecked();
    updated.boardScalePercent = boardScaleSlider_->value();
    updated.soundsEnabled = soundEnabledCheck_->isChecked();
    updated.soundsMuted = soundMutedCheck_->isChecked();
    updated.soundVolume = soundVolumeSpin_->value();
    updated.soundSet = soundSetBox_->currentText();
    return updated;
}

void PreferencesDialog::rebuildAssetLists() {
    const QString selectedPieceSet =
        pieceSetList_->currentItem() != nullptr ? pieceSetList_->currentItem()->data(Qt::UserRole).toString() : initialPreferences_.pieceSet;
    const QString selectedBoardTheme =
        boardThemeList_->currentItem() != nullptr ? boardThemeList_->currentItem()->data(Qt::UserRole).toString() : initialPreferences_.boardTheme;
    const QString selectedSoundSet =
        !soundSetBox_->currentText().isEmpty() ? soundSetBox_->currentText() : initialPreferences_.soundSet;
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

    soundSetBox_->clear();
    soundSetBox_->addItems(discoverSoundSets(assetRoot));

    selectItemById(pieceSetList_, resolvePieceSetId(selectedPieceSet, assetRoot));
    selectItemById(boardThemeList_, resolveBoardThemeId(selectedBoardTheme, assetRoot));
    const int soundIndex = soundSetBox_->findText(selectedSoundSet);
    soundSetBox_->setCurrentIndex(soundIndex >= 0 ? soundIndex : 0);
    updatePreview();
}

void PreferencesDialog::updatePreview() {
    const GuiPreferences prefs = currentPreferences();
    previewBoard_->setAssetRoot(prefs.assetRoot);
    previewBoard_->setPieceSet(resolvePieceSetId(prefs.pieceSet, prefs.assetRoot));
    previewBoard_->setBoardTheme(resolveBoardThemeId(prefs.boardTheme, prefs.assetRoot));
    previewBoard_->setShowCoordinates(prefs.showCoordinates);
    previewBoard_->setShowMoveHints(prefs.showMoveHints);
    previewBoard_->setShowSquareHighlights(prefs.showSquareHighlights);
    previewBoard_->setHighContrastBoard(prefs.highContrastBoard);
    previewBoard_->setAnimateMoves(prefs.animateMoves);
    previewBoard_->setBoardScalePercent(prefs.boardScalePercent);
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

void PreferencesDialog::emitLivePreferences() {
    updatePreview();
    emit preferencesChanged(currentPreferences());
}

}  // namespace tempo::gui
