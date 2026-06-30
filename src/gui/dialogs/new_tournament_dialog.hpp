#pragma once

#include <QDialog>

#include "core/expected.hpp"
#include "engine/option.hpp"
#include "gui/settings.hpp"
#include "tournament/tournament.hpp"

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QSpinBox;
class QDoubleSpinBox;
class QSpinBox;

namespace tempo::gui {

class NewTournamentDialog : public QDialog {
    Q_OBJECT

public:
    explicit NewTournamentDialog(
        const GuiPreferences& preferences,
        const std::vector<tempo::engine::EngineDefinition>& engines,
        QWidget* parent = nullptr);

    [[nodiscard]] tempo::core::Expected<tempo::tournament::TournamentConfig, QString> buildConfig() const;

protected:
    void accept() override;

private:
    std::vector<tempo::engine::EngineDefinition> engines_;
    QListWidget* enginesList_ = nullptr;
    QComboBox* typeBox_ = nullptr;
    QSpinBox* gamesSpin_ = nullptr;
    QSpinBox* roundsSpin_ = nullptr;
    QSpinBox* concurrencySpin_ = nullptr;
    QSpinBox* baseMinutesSpin_ = nullptr;
    QSpinBox* incrementSecondsSpin_ = nullptr;
    QLineEdit* openingsPathEdit_ = nullptr;
    QComboBox* openingsFormatBox_ = nullptr;
    QComboBox* openingsOrderBox_ = nullptr;
    QCheckBox* reversePairsCheck_ = nullptr;
    QCheckBox* sprtEnabledCheck_ = nullptr;
    QCheckBox* pentanomialCheck_ = nullptr;
    QDoubleSpinBox* elo0Spin_ = nullptr;
    QDoubleSpinBox* elo1Spin_ = nullptr;
    QDoubleSpinBox* alphaSpin_ = nullptr;
    QDoubleSpinBox* betaSpin_ = nullptr;
    QSpinBox* drawThresholdSpin_ = nullptr;
    QSpinBox* drawStreakSpin_ = nullptr;
    QSpinBox* drawMinMovesSpin_ = nullptr;
    QSpinBox* winThresholdSpin_ = nullptr;
    QSpinBox* winStreakSpin_ = nullptr;
    QSpinBox* maxMovesSpin_ = nullptr;
    QLabel* validationLabel_ = nullptr;
};

}  // namespace tempo::gui
