#pragma once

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
    QString windowFontFamily;
    QString monoFontFamily;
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

inline QString defaultWindowFontFamily() {
#if defined(Q_OS_MACOS)
    return QStringLiteral("SF Pro Text");
#elif defined(Q_OS_WIN)
    return QStringLiteral("Segoe UI");
#else
    return QStringLiteral("Noto Sans");
#endif
}

inline QString defaultMonospaceFontFamily() {
#if defined(Q_OS_MACOS)
    return QStringLiteral("SF Mono");
#elif defined(Q_OS_WIN)
    return QStringLiteral("Consolas");
#else
    return QStringLiteral("Noto Sans Mono");
#endif
}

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
    tokens.windowFontFamily = defaultWindowFontFamily();
    tokens.monoFontFamily = defaultMonospaceFontFamily();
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
    palette.setColor(QPalette::Disabled, QPalette::Text, tokens.textMuted);
    palette.setColor(QPalette::Disabled, QPalette::ButtonText, tokens.textMuted);
    return palette;
}

inline QString buildStyleSheet(const StyleTokens& tokens) {
    return QStringLiteral(
        "QWidget {"
        " color: %1;"
        " background: %2;"
        " font-family: \"%3\";"
        "}"
        "QMainWindow, QDialog, QMenuBar, QStatusBar, QToolBar { background: %2; }"
        "QMenuBar { border-bottom: 1px solid %4; }"
        "QMenuBar::item { padding: 6px 10px; border-radius: %5px; }"
        "QMenuBar::item:selected { background: %6; color: white; }"
        "QMenu { background: %7; border: 1px solid %4; padding: 6px; }"
        "QMenu::item { padding: 6px 20px 6px 10px; border-radius: %5px; }"
        "QMenu::item:selected { background: %6; color: white; }"
        "QToolBar { spacing: 6px; border: none; padding: 6px; }"
        "QToolButton {"
        " background: %7; color: %1; border: 1px solid %4; border-radius: %5px; padding: 6px 8px;"
        "}"
        "QToolButton:hover, QPushButton:hover { border-color: %8; }"
        "QToolButton:checked, QToolButton:pressed, QPushButton:pressed { background: %6; color: white; }"
        "QPushButton, QComboBox, QSpinBox, QLineEdit, QListWidget, QTableWidget, QTreeWidget, QTextEdit {"
        " background: %7; color: %1; border: 1px solid %4; border-radius: %5px;"
        "}"
        "QPushButton { padding: 8px 14px; font-weight: 650; }"
        "QPushButton:disabled { color: %11; background: %9; }"
        "QLineEdit, QComboBox, QSpinBox { padding: 7px 28px 7px 10px; min-height: 24px; }"
        "QComboBox::drop-down { border: none; width: 24px; }"
        "QComboBox QAbstractItemView { background: %7; border: 1px solid %4; selection-background-color: %6; }"
        "QLineEdit:hover, QComboBox:hover, QSpinBox:hover { border-color: %8; }"
        "QListWidget, QTableWidget, QTreeWidget { alternate-background-color: %9; selection-background-color: %6; }"
        "QScrollBar:vertical, QScrollBar:horizontal { background: %2; border: none; margin: 2px; }"
        "QScrollBar::handle:vertical, QScrollBar::handle:horizontal { background: %4; border-radius: 5px; min-height: 28px; min-width: 28px; }"
        "QScrollBar::handle:vertical:hover, QScrollBar::handle:horizontal:hover { background: %8; }"
        "QScrollBar::add-line, QScrollBar::sub-line { width: 0px; height: 0px; }"
        "QHeaderView::section { background: %9; color: %10; border: none; border-bottom: 1px solid %4; padding: 6px; }"
        "QDockWidget { color: %1; }"
        "QDockWidget::title { background: %9; border-bottom: 1px solid %4; padding: 8px 10px; }"
        "QStatusBar { border-top: 1px solid %4; }"
        "QLabel[tempoRole=\"secondary\"] { color: %10; }"
        "QLabel[tempoRole=\"muted\"] { color: %11; }"
        "QLabel[tempoRole=\"warning\"] { color: %12; font-weight: 700; }"
        "QLabel[tempoRole=\"danger\"] { color: %13; font-weight: 700; }"
        "QLabel[tempoRole=\"success\"] { color: %6; font-weight: 700; }"
        "QLabel[tempoRole=\"chip\"] {"
        " background: %9; border: 1px solid %4; border-radius: %5px; padding: 2px 8px;"
        "}"
        "QLabel[tempoRole=\"clock\"] {"
        " background: %7; border: 1px solid %4; border-radius: %14px; padding: 10px 14px;"
        " font-family: \"%15\"; font-weight: 700;"
        "}"
        "QLabel[tempoActive=\"true\"] { border: 2px solid %6; background: %9; }"
        "QLabel[tempoWarning=\"true\"] { color: %12; }"
        "QFrame[tempoRole=\"panel\"], QWidget[tempoRole=\"panel\"] {"
        " background: %7; border: 1px solid %4; border-radius: %14px;"
        "}"
        "QFrame#board_player_card { background: transparent; border: none; }"
        "QTabWidget::pane, QStackedWidget, QListWidget[tempoRole=\"sidebar\"] { border: 1px solid %4; }"
        "QTabBar::tab { background: %7; padding: 8px 12px; border: 1px solid %4; }"
        "QTabBar::tab:selected { background: %9; color: %1; }"
        "QListWidget::item:selected, QTreeWidget::item:selected { background: %6; color: white; }"
        "QAbstractItemView { outline: none; }"
        "QWidget:focus, QAbstractItemView:focus, QPushButton:focus, QToolButton:focus, QLineEdit:focus, QComboBox:focus, QSpinBox:focus {"
        " border: 2px solid %6;"
        "}"
        "QToolTip { background: %9; color: %1; border: 1px solid %4; }")
        .arg(tokens.textPrimary.name(),
             tokens.backgroundBase.name(),
             tokens.windowFontFamily,
             tokens.border.name(),
             QString::number(tokens.radiusSmall),
             tokens.accent.name(),
             tokens.surface.name(),
             tokens.accentHover.name(),
             tokens.surfaceRaised.name(),
             tokens.textSecondary.name(),
             tokens.textMuted.name(),
             tokens.warning.name(),
             tokens.danger.name(),
             QString::number(tokens.radiusMedium),
             tokens.monoFontFamily);
}

inline void applyApplicationStyle(const GuiPreferences& preferences) {
    const EffectiveTheme theme = effectiveTheme(preferences.appTheme, qApp->styleHints()->colorScheme());
    const StyleTokens tokens = styleTokens(theme);
    qApp->setProperty("tempo/effectiveTheme", theme == EffectiveTheme::Dark ? "dark" : "light");
    qApp->setProperty("tempo/windowFontFamily", tokens.windowFontFamily);
    qApp->setProperty("tempo/monoFontFamily", tokens.monoFontFamily);
    qApp->setPalette(buildPalette(tokens));
    qApp->setStyleSheet(buildStyleSheet(tokens));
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
