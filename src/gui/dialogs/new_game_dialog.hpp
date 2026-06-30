#pragma once

#include <QDialog>

#include "core/expected.hpp"
#include "engine/option.hpp"
#include "match/game.hpp"
#include "gui/settings.hpp"

class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;

namespace tempo::gui {

class NewGameDialog : public QDialog {
    Q_OBJECT

public:
    struct Config {
        tempo::match::PlayerSpec white;
        tempo::match::PlayerSpec black;
        tempo::match::StartPosition startPosition;
        tempo::match::TimeControl timeControl;
        tempo::match::AdjudicationConfig adjudication;
    };

    explicit NewGameDialog(
        const GuiPreferences& preferences,
        const std::vector<tempo::engine::EngineDefinition>& engines,
        QWidget* parent = nullptr);

    [[nodiscard]] tempo::core::Expected<Config, QString> buildConfig() const;

protected:
    void accept() override;

private:
    [[nodiscard]] tempo::core::Expected<tempo::match::PlayerSpec, QString> buildPlayer(int sideIndex) const;

    std::vector<tempo::engine::EngineDefinition> engines_;
    QComboBox* whitePlayerBox_ = nullptr;
    QComboBox* blackPlayerBox_ = nullptr;
    QLineEdit* whiteNameEdit_ = nullptr;
    QLineEdit* blackNameEdit_ = nullptr;
    QComboBox* whiteEngineBox_ = nullptr;
    QComboBox* blackEngineBox_ = nullptr;
    QComboBox* variantBox_ = nullptr;
    QComboBox* startModeBox_ = nullptr;
    QLineEdit* fenEdit_ = nullptr;
    QSpinBox* chess960Spin_ = nullptr;
    QSpinBox* baseMinutesSpin_ = nullptr;
    QSpinBox* incrementSecondsSpin_ = nullptr;
    QSpinBox* drawThresholdSpin_ = nullptr;
    QSpinBox* drawStreakSpin_ = nullptr;
    QSpinBox* drawMinMovesSpin_ = nullptr;
    QSpinBox* winThresholdSpin_ = nullptr;
    QSpinBox* winStreakSpin_ = nullptr;
    QSpinBox* maxMovesSpin_ = nullptr;
    QLabel* validationLabel_ = nullptr;
};

}  // namespace tempo::gui
