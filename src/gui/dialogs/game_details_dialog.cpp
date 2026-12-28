#include "gui/dialogs/game_details_dialog.hpp"

#include <algorithm>

#include <QComboBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>

#include "gui/dialogs/dialog_chrome.hpp"

namespace tempo::gui {

GameDetailsDialog::GameDetailsDialog(const GameDetails& details, bool resultChangeable, QWidget* parent) : QDialog(parent) {
    setWindowTitle(QStringLiteral("About the Game"));
    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(14);
    auto* form = new QFormLayout;
    const auto add = [&](const QString& name, const QString& text) {
        auto* edit = new QLineEdit(text, this);
        edit->setAccessibleName(name);
        form->addRow(name, edit);
        return edit;
    };
    whiteEdit_ = add(QStringLiteral("White"), details.white);
    blackEdit_ = add(QStringLiteral("Black"), details.black);
    resultBox_ = new QComboBox(this);
    resultBox_->setAccessibleName(QStringLiteral("Result"));
    resultBox_->addItem(QStringLiteral("White won"), QStringLiteral("1-0"));
    resultBox_->addItem(QStringLiteral("Black won"), QStringLiteral("0-1"));
    resultBox_->addItem(QStringLiteral("Draw"), QStringLiteral("1/2-1/2"));
    resultBox_->addItem(QStringLiteral("No result"), QStringLiteral("*"));
    resultBox_->setCurrentIndex(std::max(0, resultBox_->findData(details.result)));
    resultBox_->setEnabled(resultChangeable);
    form->addRow(QStringLiteral("Result"), resultBox_);
    eventEdit_ = add(QStringLiteral("Event"), details.event);
    dateEdit_ = add(QStringLiteral("Date"), details.date);
    dateEdit_->setPlaceholderText(QStringLiteral("Year.month.day, such as 2026.12.28"));
    siteEdit_ = add(QStringLiteral("Site"), details.site);
    layout->addLayout(form);
    layout->addStretch(1);

    auto* cancel = new QPushButton(QStringLiteral("Cancel"), this);
    auto* save = new QPushButton(QStringLiteral("Save"), this);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(save, &QPushButton::clicked, this, &QDialog::accept);
    layout->addLayout(createDialogButtonRow(cancel, save));
    connect(dateEdit_, &QLineEdit::textChanged, save, [save](const QString& text) {
        static const QRegularExpression date(QStringLiteral(R"(^([0-9]{4}|\?{4})\.([0-9]{2}|\?\?)\.([0-9]{2}|\?\?)$)"));
        const bool possible = text.trimmed().isEmpty() || date.match(text.trimmed()).hasMatch();
        save->setEnabled(possible);
        save->setToolTip(possible ? QString() : QStringLiteral("The date has to look like 2026.12.28."));
    });
    polishDialogControls(this);
    fitDialogToScreen(this, QSize(440, 360));
}

GameDetails GameDetailsDialog::details() const {
    return {whiteEdit_->text().trimmed(), blackEdit_->text().trimmed(), resultBox_->currentData().toString(),
        eventEdit_->text().trimmed(), dateEdit_->text().trimmed(), siteEdit_->text().trimmed()};
}

}  // namespace tempo::gui
