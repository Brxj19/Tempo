#pragma once

#include <QDialog>

class QComboBox;
class QLineEdit;

namespace tempo::gui {

/// Who played a game, when and where, as it is written to its PGN file.
struct GameDetails {
    QString white;
    QString black;
    /// "1-0", "0-1", "1/2-1/2" or "*".
    QString result;
    QString event;
    /// "2026.12.28", with question marks for what nobody knows, or nothing.
    QString date;
    QString site;
};

class GameDetailsDialog : public QDialog {
    Q_OBJECT

public:
    /// The result of a game that was played here is decided, so it can't be changed.
    GameDetailsDialog(const GameDetails& details, bool resultChangeable, QWidget* parent = nullptr);

    [[nodiscard]] GameDetails details() const;

private:
    QLineEdit* whiteEdit_ = nullptr;
    QLineEdit* blackEdit_ = nullptr;
    QComboBox* resultBox_ = nullptr;
    QLineEdit* eventEdit_ = nullptr;
    QLineEdit* dateEdit_ = nullptr;
    QLineEdit* siteEdit_ = nullptr;
};

}  // namespace tempo::gui
