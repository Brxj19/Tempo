#include "gui/dialogs/save_pgn_dialog.hpp"

#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>

namespace tempo::gui {

QString askForPgnPath(QWidget* parent, const QString& title, const QString& suggestion) {
    return withPgnSuffix(parent,
        QFileDialog::getSaveFileName(parent, title, suggestion, QStringLiteral("PGN Files (*.pgn)")));
}

QString withPgnSuffix(QWidget* parent, const QString& chosen) {
    if (chosen.isEmpty() || chosen.endsWith(QLatin1String(".pgn"), Qt::CaseInsensitive)) {
        return chosen;
    }
    const QString path = chosen + QStringLiteral(".pgn");
    if (!QFileInfo::exists(path)) {
        return path;
    }
    QMessageBox box(QMessageBox::Question, QStringLiteral("Replace File"),
        QStringLiteral("%1 is there already. Do you want to replace it?").arg(QFileInfo(path).fileName()),
        QMessageBox::Cancel, parent);
    const QPushButton* yes = box.addButton(QStringLiteral("Replace"), QMessageBox::AcceptRole);
    box.setDefaultButton(QMessageBox::Cancel);
    box.exec();
    return box.clickedButton() == yes ? path : QString();
}

}  // namespace tempo::gui
