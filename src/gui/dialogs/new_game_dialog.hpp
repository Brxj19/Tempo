#pragma once

#include <QDialog>

#include "core/expected.hpp"
#include "match/game.hpp"
#include "gui/settings.hpp"

class QComboBox;
class QLineEdit;
class QSpinBox;

namespace tempo::gui {

class NewGameDialog : public QDialog {
    Q_OBJECT

public:
    struct Config {
        tempo::match::StartPosition startPosition;
        tempo::match::TimeControl timeControl;
    };

    explicit NewGameDialog(const GuiPreferences& preferences, QWidget* parent = nullptr);

    [[nodiscard]] tempo::core::Expected<Config, QString> buildConfig() const;

protected:
    void accept() override;

private:
    QComboBox* variantBox_ = nullptr;
    QComboBox* startModeBox_ = nullptr;
    QLineEdit* fenEdit_ = nullptr;
    QSpinBox* chess960Spin_ = nullptr;
    QSpinBox* baseMinutesSpin_ = nullptr;
    QSpinBox* incrementSecondsSpin_ = nullptr;
};

}  // namespace tempo::gui
