#pragma once

#include <vector>

#include <QDialog>
#include <QString>

#include "engine/option.hpp"

class QListWidget;

namespace tempo::gui {

class EngineManagerDialog : public QDialog {
    Q_OBJECT

public:
    explicit EngineManagerDialog(
        const std::vector<tempo::engine::EngineDefinition>& engines,
        QWidget* parent = nullptr);

    [[nodiscard]] const std::vector<tempo::engine::EngineDefinition>& engines() const;
    [[nodiscard]] bool wasModified() const;
    [[nodiscard]] QString lastChangeMessage() const;

private:
    void refreshList();

    std::vector<tempo::engine::EngineDefinition> engines_;
    QListWidget* listWidget_ = nullptr;
    bool modified_ = false;
    QString lastChangeMessage_;
};

}  // namespace tempo::gui
