#pragma once

#include <utility>

#include <QString>
#include <QPalette>
#include <QApplication>
#include <QStyle>
#include <QStyleHints>
#include <QWidget>

#include "gui/settings.hpp"

namespace tempo::gui {

enum class EffectiveTheme {
    Light,
    Dark
};

struct StyleTokens {
    int radiusSmall = 4;
    int radiusMedium = 8;
    int space4 = 4;
    int space8 = 8;
    int space12 = 12;
    int space16 = 16;
    int space24 = 24;
    int space32 = 32;

    QColor backgroundBase;
    QColor surface;
    QColor surfaceRaised;
    QColor border;
    QColor textPrimary;
    QColor textSecondary;
    QColor textMuted;
    QColor accent;
    QColor accentHover;
    QColor positive;
    QColor warning;
    QColor danger;
    QColor boardHighlightLastMove;
    QColor boardHighlightSelected;
    QColor boardHighlightCheck;
    QColor boardHintQuiet;
    QColor boardHintCapture;
    QColor boardHover;
};

inline EffectiveTheme effectiveTheme(AppTheme appTheme, Qt::ColorScheme colorScheme) {
    if (appTheme == AppTheme::Light) {
        return EffectiveTheme::Light;
    }
    if (appTheme == AppTheme::Dark) {
        return EffectiveTheme::Dark;
    }
    return colorScheme == Qt::ColorScheme::Dark ? EffectiveTheme::Dark : EffectiveTheme::Light;
}

inline StyleTokens styleTokens(EffectiveTheme theme) {
    StyleTokens tokens;
    tokens.boardHighlightLastMove = QColor(205, 210, 106, 115);
    tokens.boardHighlightSelected = QColor(74, 144, 217, 115);
    tokens.boardHighlightCheck = QColor(204, 91, 84, 155);
    tokens.boardHintQuiet = QColor(20, 18, 16, 72);
    tokens.boardHintCapture = QColor(20, 18, 16, 110);
    tokens.boardHover = QColor(74, 144, 217, 80);

    if (theme == EffectiveTheme::Dark) {
        tokens.backgroundBase = QColor(QStringLiteral("#1b1a18"));
        tokens.surface = QColor(QStringLiteral("#24221f"));
        tokens.surfaceRaised = QColor(QStringLiteral("#2d2a26"));
        tokens.border = QColor(QStringLiteral("#3a3733"));
        tokens.textPrimary = QColor(QStringLiteral("#e8e6e3"));
        tokens.textSecondary = QColor(QStringLiteral("#a8a39c"));
        tokens.textMuted = QColor(QStringLiteral("#766f67"));
        tokens.accent = QColor(QStringLiteral("#4a90d9"));
        tokens.accentHover = QColor(QStringLiteral("#5a9fe6"));
        tokens.positive = QColor(QStringLiteral("#7fa650"));
        tokens.warning = QColor(QStringLiteral("#d6a13d"));
        tokens.danger = QColor(QStringLiteral("#cc5b54"));
    } else {
        tokens.backgroundBase = QColor(QStringLiteral("#faf9f7"));
        tokens.surface = QColor(QStringLiteral("#ffffff"));
        tokens.surfaceRaised = QColor(QStringLiteral("#f1efec"));
        tokens.border = QColor(QStringLiteral("#e3e0db"));
        tokens.textPrimary = QColor(QStringLiteral("#1e1c1a"));
        tokens.textSecondary = QColor(QStringLiteral("#6b655d"));
        tokens.textMuted = QColor(QStringLiteral("#8a837b"));
        tokens.accent = QColor(QStringLiteral("#3f7fc4"));
        tokens.accentHover = QColor(QStringLiteral("#5a9fe6"));
        tokens.positive = QColor(QStringLiteral("#5f8e35"));
        tokens.warning = QColor(QStringLiteral("#b57f18"));
        tokens.danger = QColor(QStringLiteral("#bc4f48"));
    }

    return tokens;
}

inline StyleTokens currentStyleTokens() {
    const QVariant themeValue = qApp->property("tempo/effectiveTheme");
    const auto theme = themeValue.toString() == QStringLiteral("dark")
        ? EffectiveTheme::Dark
        : EffectiveTheme::Light;
    return styleTokens(theme);
}

inline QPalette buildPalette(const StyleTokens& tokens) {
    QPalette palette;
    palette.setColor(QPalette::Window, tokens.backgroundBase);
    palette.setColor(QPalette::WindowText, tokens.textPrimary);
    palette.setColor(QPalette::Base, tokens.surface);
    palette.setColor(QPalette::AlternateBase, tokens.surfaceRaised);
    palette.setColor(QPalette::ToolTipBase, tokens.surfaceRaised);
    palette.setColor(QPalette::ToolTipText, tokens.textPrimary);
    palette.setColor(QPalette::Text, tokens.textPrimary);
    palette.setColor(QPalette::Button, tokens.surface);
    palette.setColor(QPalette::ButtonText, tokens.textPrimary);
    palette.setColor(QPalette::BrightText, tokens.textPrimary);
    palette.setColor(QPalette::Highlight, tokens.accent);
    palette.setColor(QPalette::HighlightedText, QColor(Qt::white));
    palette.setColor(QPalette::PlaceholderText, tokens.textMuted);
    palette.setColor(QPalette::Link, tokens.accent);
    palette.setColor(QPalette::Disabled, QPalette::WindowText, tokens.textMuted);
    palette.setColor(QPalette::Disabled, QPalette::Text, tokens.textMuted);
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, tokens.textMuted);
    return palette;
}

/// `part` of the first colour on the second one.
[[nodiscard]] inline QColor blended(const QColor& upper, const QColor& lower, double part) {
    const auto mix = [&](int a, int b) { return static_cast<int>(a * part + b * (1.0 - part)); };
    return {mix(upper.red(), lower.red()), mix(upper.green(), lower.green()), mix(upper.blue(), lower.blue())};
}

/// The colours the style sheet can name, such as "@border".
inline QString withTokens(QString styleSheet, const StyleTokens& tokens, EffectiveTheme theme) {
    const std::pair<const char*, QString> values[] = {
        {"@textPrimary", tokens.textPrimary.name()},
        {"@textSecondary", tokens.textSecondary.name()},
        {"@textMuted", tokens.textMuted.name()},
        {"@base", tokens.backgroundBase.name()},
        {"@raised", tokens.surfaceRaised.name()},
        {"@surface", tokens.surface.name()},
        {"@border", tokens.border.name()},
        {"@accentHover", tokens.accentHover.name()},
        {"@accent", tokens.accent.name()},
        {"@chosen", blended(tokens.accent, tokens.surface, 0.25).name()},
        {"@warning", tokens.warning.name()},
        {"@danger", tokens.danger.name()},
        {"@positive", tokens.positive.name()},
        {"@radius", QString::number(tokens.radiusSmall)},
        {"@theme", theme == EffectiveTheme::Dark ? QStringLiteral("dark") : QStringLiteral("light")},
    };
    for (const auto& [name, value] : values) {
        styleSheet.replace(QLatin1String(name), value);
    }
    return styleSheet;
}

/// Every control has the same border width in every state, so nothing moves when it gets the focus.
inline QString buildStyleSheet(const StyleTokens& tokens, EffectiveTheme theme) {
    return withTokens(QStringLiteral(R"(
QMenuBar { background: @base; border-bottom: 1px solid @border; }
QMenuBar::item { padding: 5px 10px; border-radius: @radiuspx; background: transparent; }
QMenuBar::item:selected { background: @raised; }
QMenu { background: @surface; border: 1px solid @border; padding: 5px; }
QMenu::item { padding: 6px 24px 6px 12px; border-radius: @radiuspx; }
QMenu::item:selected { background: @accent; color: white; }
QMenu::item:disabled { color: @textMuted; background: transparent; }
QMenu::separator { height: 1px; background: @border; margin: 5px 8px; }

QToolBar { background: @base; border: none; border-bottom: 1px solid @border; padding: 5px 8px; spacing: 2px; }
QToolBar::separator { width: 1px; background: @border; margin: 6px 6px; }
QToolButton { background: transparent; border: 1px solid transparent; border-radius: @radiuspx; padding: 5px 9px; }
QToolButton:hover { background: @raised; }
QToolButton:pressed, QToolButton:checked { background: @raised; border-color: @border; }
QToolButton:focus { border-color: @accent; }
QToolButton:disabled { color: @textMuted; }
/* Pieces of both colours have to stay visible, so their buttons look like board squares. */
QWidget[tempoRole="palette"] QToolButton { background: #c9a36b; padding: 3px 8px; }
QWidget[tempoRole="palette"] QToolButton:hover { background: #d8b582; }
QWidget[tempoRole="palette"] QToolButton:checked { background: #e4cd6f; border: 2px solid @accent; }

QPushButton { background: @surface; border: 1px solid @border; border-radius: @radiuspx; padding: 7px 16px; }
QPushButton:hover { background: @raised; }
QPushButton:pressed { background: @border; }
QPushButton:focus { border-color: @accent; }
QPushButton:default { background: @accent; border-color: @accent; color: white; }
QPushButton:default:hover { background: @accentHover; }
QPushButton:default:focus { border-color: @textPrimary; }
QPushButton:disabled { color: @textMuted; background: @base; border-color: @border; }

QDialogButtonBox { dialogbuttonbox-buttons-have-icons: 0; }

QLineEdit, QComboBox, QAbstractSpinBox {
    background: @surface; border: 1px solid @border; border-radius: @radiuspx; padding: 4px 9px; min-height: 20px;
    selection-background-color: @accent; selection-color: white;
}
QLineEdit:hover, QComboBox:hover, QAbstractSpinBox:hover { border-color: @textMuted; }
QLineEdit:focus, QComboBox:focus, QAbstractSpinBox:focus { border-color: @accent; }
QLineEdit:disabled, QComboBox:disabled, QAbstractSpinBox:disabled { color: @textMuted; background: @base; }
QComboBox::drop-down { subcontrol-origin: border; subcontrol-position: center right; width: 26px; border: none; }
QComboBox::down-arrow { image: url(:/ui/chevron-down-@theme.svg); width: 12px; height: 12px; }
QComboBox::down-arrow:disabled { image: url(:/ui/chevron-down-@theme-off.svg); }
QComboBox QAbstractItemView {
    background: @surface; border: 1px solid @border; padding: 4px; selection-background-color: @accent; selection-color: white;
}
QAbstractSpinBox { padding-right: 24px; }
QAbstractSpinBox::up-button {
    subcontrol-origin: border; subcontrol-position: top right; width: 22px; border: none; margin-top: 2px;
}
QAbstractSpinBox::down-button {
    subcontrol-origin: border; subcontrol-position: bottom right; width: 22px; border: none; margin-bottom: 2px;
}
QAbstractSpinBox::up-arrow { image: url(:/ui/chevron-up-@theme.svg); width: 10px; height: 10px; }
QAbstractSpinBox::down-arrow { image: url(:/ui/chevron-down-@theme.svg); width: 10px; height: 10px; }
QAbstractSpinBox::up-arrow:disabled, QAbstractSpinBox::up-arrow:off { image: url(:/ui/chevron-up-@theme-off.svg); }
QAbstractSpinBox::down-arrow:disabled, QAbstractSpinBox::down-arrow:off { image: url(:/ui/chevron-down-@theme-off.svg); }

QCheckBox { spacing: 8px; background: transparent; }
QCheckBox:disabled { color: @textMuted; }
QCheckBox::indicator, QAbstractItemView::indicator {
    width: 16px; height: 16px; border: 1px solid @textMuted; border-radius: 3px; background: @surface;
}
QCheckBox::indicator:checked, QAbstractItemView::indicator:checked {
    background: @accent; border-color: @accent; image: url(:/ui/check.svg);
}
QCheckBox::indicator:focus { border-color: @accent; }

QGroupBox { border: none; border-top: 1px solid @border; margin-top: 20px; padding: 10px 0 0 0; font-weight: 600; }
QGroupBox::title { subcontrol-origin: margin; subcontrol-position: top left; padding: 0 8px 0 0; }
QGroupBox > QWidget { font-weight: 400; }

QListWidget, QTableView, QTreeWidget, QTextEdit, QPlainTextEdit {
    background: @surface; alternate-background-color: @surface; border: 1px solid @border; border-radius: @radiuspx;
    gridline-color: transparent; selection-background-color: @accent; selection-color: white;
}
QListWidget:focus, QTableView:focus, QTextEdit:focus, QPlainTextEdit:focus { border-color: @accent; }
QPlainTextEdit { background: @base; padding: 4px; }
QListWidget { padding: 4px; }
QListWidget::item { padding: 5px 6px; border-radius: 3px; }
QListWidget::item:selected, QTableView::item:selected { background: @accent; color: white; }
QTableView::item { padding: 2px 6px; }
QAbstractItemView { outline: none; }
QHeaderView { background: @surface; }
QHeaderView::section {
    background: @surface; color: @textSecondary; border: none; border-bottom: 1px solid @border; padding: 5px 6px; font-weight: 400;
}
QHeaderView::section:vertical { border: none; color: @textMuted; }
QTableCornerButton::section { background: @surface; border: none; border-bottom: 1px solid @border; }

QDockWidget { font-weight: 600; titlebar-close-icon: none; titlebar-normal-icon: none; }
QDockWidget::title { background: @base; padding: 9px 10px 5px 10px; text-align: left; }
QDockWidget > QWidget { font-weight: 400; }
QMainWindow::separator { background: @border; width: 1px; height: 1px; }
QMainWindow::separator:hover { background: @accent; }
QTabBar::tab { background: transparent; color: @textSecondary; padding: 7px 12px; border: none; border-bottom: 2px solid transparent; }
QTabBar::tab:selected { color: @textPrimary; border-bottom-color: @accent; }
QTabBar#game_tab_bar { background: @surface; }
QTabBar#game_tab_bar::tab { padding: 7px 8px 7px 12px; border-right: 1px solid @border; border-bottom: 1px solid @border; border-top: 2px solid transparent; }
QTabBar#game_tab_bar::tab:selected { background: @base; border-top-color: @accent; border-bottom-color: @base; }
QTabBar#game_tab_bar::tab:hover:!selected { color: @textPrimary; }
QToolButton#tab_close_button { background: transparent; border: none; border-radius: 3px; padding: 0; min-width: 16px; max-width: 16px; min-height: 16px; max-height: 16px; image: url(:/ui/close-@theme.svg); }
QToolButton#tab_close_button:hover { background: @border; }
QTabBar#analysis_tabs { background: @base; }
QTabBar#analysis_tabs::tab { padding: 8px 14px; border-bottom: 2px solid transparent; }
QFrame#analysis_tabs_line { background: @border; border: none; }
QTabBar#analysis_tabs::tab:selected { font-weight: 600; border-bottom-color: @accent; }
QTabBar#analysis_tabs::tab:hover:!selected { color: @textPrimary; }
QToolButton#navigation_button { background: @surface; border-color: @border; padding: 7px 9px; }
QToolButton#navigation_button:hover { background: @raised; }
QToolButton#mark_button { background: @raised; border-color: @border; padding: 6px 2px 5px 2px; color: @textSecondary; }
QToolButton#mark_button:hover { border-color: @textMuted; }
QToolButton#mark_button:checked { background: @chosen; border-color: @accent; color: @textPrimary; }
QPushButton#pill_button { background: transparent; border: 1px solid @border; border-radius: 15px; min-height: 20px; padding: 4px 14px; color: @textSecondary; }
QPushButton#pill_button:hover { border-color: @textMuted; }
QPushButton#pill_button:checked { background: @chosen; border-color: @accent; color: @textPrimary; }
QPushButton#link_button { background: transparent; border: none; color: @accent; padding: 2px 0; }
QPushButton#link_button:hover, QPushButton#link_button:focus { text-decoration: underline; }
QStatusBar { background: @base; border-top: 1px solid @border; color: @textSecondary; }
QStatusBar::item { border: none; }
QScrollArea, QScrollArea > QWidget > QWidget { background: transparent; border: none; }

QScrollBar:vertical { background: transparent; width: 10px; margin: 0; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 0; }
QScrollBar::handle { background: @border; border-radius: 4px; margin: 1px; }
QScrollBar::handle:vertical { min-height: 28px; }
QScrollBar::handle:horizontal { min-width: 28px; }
QScrollBar::handle:hover { background: @textMuted; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }

QSlider::groove:horizontal { height: 4px; border-radius: 2px; background: @border; }
QSlider::sub-page:horizontal { background: @accent; border-radius: 2px; }
QSlider::handle:horizontal { width: 14px; margin: -5px 0; border-radius: 7px; background: @accent; }
QProgressBar { background: @border; border: none; border-radius: 2px; }
QProgressBar::chunk { background: @accent; border-radius: 2px; }

QLabel { background: transparent; }
QLabel[tempoRole="heading"] { font-weight: 600; }
QLabel[tempoRole="secondary"] { color: @textSecondary; }
QLabel[tempoRole="muted"] { color: @textMuted; }
QLabel[tempoRole="warning"] { color: @warning; font-weight: 600; }
QLabel[tempoRole="danger"] { color: @danger; font-weight: 600; }
QLabel[tempoRole="success"] { color: @positive; font-weight: 600; }
QFrame[tempoRole="panel"], QWidget[tempoRole="panel"] { background: @surface; border: 1px solid @border; border-radius: @radiuspx; }
QFrame[tempoRole="card"] { background: @surface; border: 1px solid @border; border-radius: 8px; }
QFrame[tempoRole="line"] { background: @border; border: none; }
QToolTip { background: @surface; color: @textPrimary; border: 1px solid @border; padding: 4px; }
)"), tokens, theme);
}

inline void applyApplicationStyle(const GuiPreferences& preferences) {
    const EffectiveTheme theme = effectiveTheme(preferences.appTheme, qApp->styleHints()->colorScheme());
    const StyleTokens tokens = styleTokens(theme);
    qApp->setProperty("tempo/effectiveTheme", theme == EffectiveTheme::Dark ? "dark" : "light");
    // Preferences are applied on every change in their dialog, and a new style sheet restyles everything.
    if (qApp->property("tempo/styledTheme") == qApp->property("tempo/effectiveTheme")) {
        return;
    }
    qApp->setProperty("tempo/styledTheme", qApp->property("tempo/effectiveTheme"));
    // One style on every system. The native Mac style ignores parts of the sheet and loses the arrows.
    qApp->setStyle(QStringLiteral("Fusion"));
    qApp->setPalette(buildPalette(tokens));
    qApp->setStyleSheet(buildStyleSheet(tokens, theme));
}

inline void repolish(QWidget* widget) {
    if (widget == nullptr) {
        return;
    }
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

}  // namespace tempo::gui
