#include "gui/dialogs/engine_manager_dialog.hpp"

#include <memory>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QHash>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QThread>
#include <QVBoxLayout>

#include "gui/dialogs/dialog_chrome.hpp"
#include "gui/engine_support.hpp"
#include "gui/types.hpp"

namespace tempo::gui {
namespace {

QString optionValue(
    const tempo::engine::EngineDefinition& definition,
    const tempo::engine::EngineOption& option) {
    const auto it = definition.storedOptionValues.find(option.name);
    if (it != definition.storedOptionValues.end()) {
        return QString::fromStdString(it->second);
    }
    return QString::fromStdString(option.defaultValue);
}

EngineProbeResult probeEngineDefinition(tempo::engine::EngineDefinition definition) {
    EngineProbeResult result;
    std::optional<tempo::engine::EngineError> error;
    auto engine = createEngineInstance(definition);
    engine->errorOccurred.connect([&](const tempo::engine::EngineError& engineError) { error = engineError; });
    engine->start();
    if (error.has_value()) {
        result.error = QString::fromStdString(error->message);
        return result;
    }

    definition = engine->definition();
    definition.advertisedOptions = engine->advertisedOptions();
    engine->quit();
    result.success = true;
    result.definition = std::move(definition);
    return result;
}

class EngineEditorDialog final : public QDialog {
public:
    EngineEditorDialog(
        const tempo::engine::EngineDefinition& definition,
        QWidget* parent = nullptr)
        : QDialog(parent),
          definition_(definition) {
        setWindowTitle("Engine");

        auto* layout = new QVBoxLayout(this);
        layout->setSpacing(12);
        layout->addWidget(createDialogIntro(
        "Choose the engine's program, then press Test Launch to load its name and options.",
            this));
        auto* content = new QWidget(this);
        auto* contentLayout = new QVBoxLayout(content);
        contentLayout->setContentsMargins(0, 0, 0, 0);
        contentLayout->setSpacing(12);
        auto* form = new QFormLayout;

        nameEdit_ = new QLineEdit(QString::fromStdString(definition.name), this);
        protocolBox_ = new QComboBox(this);
        protocolBox_->addItems({"UCI", "CECP"});
        protocolBox_->setCurrentIndex(definition.protocol == tempo::engine::EngineProtocol::Cecp ? 1 : 0);
        exeEdit_ = new QLineEdit(QString::fromStdString(definition.executablePath), this);
        auto* browseButton = new QPushButton("Browse...", this);
        auto* exeRow = new QHBoxLayout;
        exeRow->addWidget(exeEdit_, 1);
        exeRow->addWidget(browseButton);

        workingDirEdit_ = new QLineEdit(QString::fromStdString(definition.workingDirectory), this);
        QStringList arguments;
        for (const std::string& argument : definition.arguments) {
            arguments.push_back(QString::fromStdString(argument));
        }
        argsEdit_ = new QLineEdit(arguments.join(' '), this);
        transcriptEnabledBox_ = new QCheckBox("Save everything the engine says", this);
        transcriptEnabledBox_->setChecked(definition.transcriptEnabled);
        transcriptPathEdit_ = new QLineEdit(QString::fromStdString(definition.transcriptPath), this);

        detectedNameLabel_ = new QLabel(QString::fromStdString(definition.detectedName), this);
        detectedAuthorLabel_ = new QLabel(QString::fromStdString(definition.detectedAuthor), this);
        probeStatusLabel_ = new QLabel(this);
        probeButton_ = new QPushButton("Test Launch", this);

        optionLayout_ = new QFormLayout;
        auto* optionWrapper = new QWidget(this);
        optionWrapper->setLayout(optionLayout_);

        form->addRow("Name", nameEdit_);
        form->addRow("Protocol", protocolBox_);
        form->addRow("Executable", exeRow);
        form->addRow("Working folder", workingDirEdit_);
        form->addRow("Arguments", argsEdit_);
        form->addRow("", transcriptEnabledBox_);
        form->addRow("Transcript file", transcriptPathEdit_);
        form->addRow("Name it reports", detectedNameLabel_);
        form->addRow("Author", detectedAuthorLabel_);
        form->addRow("", probeButton_);
        form->addRow("Test result", probeStatusLabel_);
        form->addRow("Options", optionWrapper);
        contentLayout->addLayout(form);
        layout->addWidget(createDialogScrollArea(content, this), 1);

        auto* cancelButton = new QPushButton("Cancel", this);
        auto* primaryButton = new QPushButton("Save Engine", this);
        connect(primaryButton, &QPushButton::clicked, this, &QDialog::accept);
        connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
        layout->addLayout(createDialogButtonRow(cancelButton, primaryButton));
        polishDialogControls(this);
        fitDialogToScreen(this, QSize(640, 680));

        connect(browseButton, &QPushButton::clicked, this, [this]() {
            const QString path = QFileDialog::getOpenFileName(this, "Engine Executable");
            if (!path.isEmpty()) {
                exeEdit_->setText(path);
            }
        });
        connect(probeButton_, &QPushButton::clicked, this, [this]() {
            const auto definition = collectedDefinition();
            if (definition.executablePath.empty()) {
                probeStatusLabel_->setText("Select an executable first");
                return;
            }

            probeButton_->setEnabled(false);
            probeStatusLabel_->setText("Probing...");
            probeResult_ = std::make_shared<EngineProbeResult>();
            probeThread_ = QThread::create([definition, result = probeResult_]() {
                *result = probeEngineDefinition(definition);
            });
            connect(probeThread_, &QThread::finished, this, [this]() {
                probeButton_->setEnabled(true);
                if (probeResult_->success) {
                    definition_ = probeResult_->definition;
                    currentOptions_ = definition_.advertisedOptions;
                    if (nameEdit_->text().trimmed().isEmpty()) {
                        nameEdit_->setText(QString::fromStdString(definition_.detectedName));
                    }
                    detectedNameLabel_->setText(QString::fromStdString(definition_.detectedName));
                    detectedAuthorLabel_->setText(QString::fromStdString(definition_.detectedAuthor));
                    probeStatusLabel_->setText("Handshake succeeded");
                    rebuildOptionEditors();
                } else {
                    probeStatusLabel_->setText(probeResult_->error);
                }
                probeThread_->deleteLater();
                probeThread_ = nullptr;
            });
            probeThread_->start();
        });

        currentOptions_ = definition.advertisedOptions;
        rebuildOptionEditors();
    }

    ~EngineEditorDialog() override {
        if (probeThread_ != nullptr) {
            probeThread_->wait();
        }
    }

    [[nodiscard]] tempo::engine::EngineDefinition definition() const {
        auto definition = collectedDefinition();
        definition.storedOptionValues.clear();
        definition.detectedName = detectedNameLabel_->text().toStdString();
        definition.detectedAuthor = detectedAuthorLabel_->text().toStdString();
        definition.advertisedOptions = currentOptions_;
        for (const tempo::engine::EngineOption& option : currentOptions_) {
            if (option.type == tempo::engine::EngineOptionType::Button) {
                continue;
            }

            QWidget* widget = optionWidgets_.value(QString::fromStdString(option.name), nullptr);
            if (auto* spinBox = qobject_cast<QSpinBox*>(widget)) {
                definition.storedOptionValues[option.name] = std::to_string(spinBox->value());
            } else if (auto* checkBox = qobject_cast<QCheckBox*>(widget)) {
                definition.storedOptionValues[option.name] = checkBox->isChecked() ? "true" : "false";
            } else if (auto* comboBox = qobject_cast<QComboBox*>(widget)) {
                definition.storedOptionValues[option.name] = comboBox->currentText().toStdString();
            } else if (auto* lineEdit = qobject_cast<QLineEdit*>(widget)) {
                definition.storedOptionValues[option.name] = lineEdit->text().toStdString();
            }
        }
        if (definition.name.empty() && !definition.detectedName.empty()) {
            definition.name = definition.detectedName;
        }
        return definition;
    }

private:
    [[nodiscard]] tempo::engine::EngineDefinition collectedDefinition() const {
        tempo::engine::EngineDefinition definition = definition_;
        definition.name = nameEdit_->text().trimmed().toStdString();
        definition.executablePath = exeEdit_->text().trimmed().toStdString();
        definition.protocol = protocolBox_->currentIndex() == 1
            ? tempo::engine::EngineProtocol::Cecp
            : tempo::engine::EngineProtocol::Uci;
        definition.workingDirectory = workingDirEdit_->text().trimmed().toStdString();
        definition.arguments.clear();
        for (const QString& argument : argsEdit_->text().split(' ', Qt::SkipEmptyParts)) {
            definition.arguments.push_back(argument.toStdString());
        }
        definition.transcriptEnabled = transcriptEnabledBox_->isChecked();
        definition.transcriptPath = transcriptPathEdit_->text().trimmed().toStdString();
        return definition;
    }

    void rebuildOptionEditors() {
        while (QLayoutItem* item = optionLayout_->takeAt(0)) {
            delete item->widget();
            delete item;
        }
        optionWidgets_.clear();

        if (currentOptions_.empty()) {
            optionLayout_->addRow(new QLabel("Run Test Launch to discover engine options.", this));
            return;
        }

        for (const tempo::engine::EngineOption& option : currentOptions_) {
            const QString optionName = QString::fromStdString(option.name);
            QWidget* widget = nullptr;
            if (option.type == tempo::engine::EngineOptionType::Spin) {
                auto* spinBox = new QSpinBox(this);
                spinBox->setRange(option.minValue.value_or(0), option.maxValue.value_or(999999));
                spinBox->setValue(optionValue(definition_, option).toInt());
                widget = spinBox;
            } else if (option.type == tempo::engine::EngineOptionType::Check) {
                auto* checkBox = new QCheckBox(this);
                const QString value = optionValue(definition_, option).toLower();
                checkBox->setChecked(value == "true" || value == "1");
                widget = checkBox;
            } else if (option.type == tempo::engine::EngineOptionType::Combo) {
                auto* comboBox = new QComboBox(this);
                for (const std::string& value : option.comboValues) {
                    comboBox->addItem(QString::fromStdString(value));
                }
                comboBox->setCurrentText(optionValue(definition_, option));
                widget = comboBox;
            } else if (option.type == tempo::engine::EngineOptionType::Button) {
                auto* button = new QPushButton("Send on Start", this);
                button->setEnabled(false);
                widget = button;
            } else {
                auto* lineEdit = new QLineEdit(optionValue(definition_, option), this);
                widget = lineEdit;
            }

            optionWidgets_.insert(optionName, widget);
            optionLayout_->addRow(optionName, widget);
        }
    }

    tempo::engine::EngineDefinition definition_;
    std::vector<tempo::engine::EngineOption> currentOptions_;
    QHash<QString, QWidget*> optionWidgets_;
    std::shared_ptr<EngineProbeResult> probeResult_;
    QThread* probeThread_ = nullptr;

    QLineEdit* nameEdit_ = nullptr;
    QComboBox* protocolBox_ = nullptr;
    QLineEdit* exeEdit_ = nullptr;
    QLineEdit* workingDirEdit_ = nullptr;
    QLineEdit* argsEdit_ = nullptr;
    QCheckBox* transcriptEnabledBox_ = nullptr;
    QLineEdit* transcriptPathEdit_ = nullptr;
    QLabel* detectedNameLabel_ = nullptr;
    QLabel* detectedAuthorLabel_ = nullptr;
    QLabel* probeStatusLabel_ = nullptr;
    QPushButton* probeButton_ = nullptr;
    QFormLayout* optionLayout_ = nullptr;
};

}  // namespace

EngineManagerDialog::EngineManagerDialog(
    const std::vector<tempo::engine::EngineDefinition>& engines,
    QWidget* parent)
    : QDialog(parent),
      engines_(engines) {
    setWindowTitle("Engine Manager");

    auto* layout = new QVBoxLayout(this);
    layout->setSpacing(12);
    layout->addWidget(createDialogIntro(
        "The chess engines that Tempo can use.",
        this));
    listWidget_ = new QListWidget(this);
    listWidget_->setAccessibleName(QStringLiteral("Registered engines"));
    layout->addWidget(listWidget_);

    auto* buttonsRow = new QHBoxLayout;
    auto* addButton = new QPushButton("Add...", this);
    auto* editButton = new QPushButton("Edit...", this);
    auto* removeButton = new QPushButton("Remove", this);
    buttonsRow->addWidget(addButton);
    buttonsRow->addWidget(editButton);
    buttonsRow->addWidget(removeButton);
    layout->addLayout(buttonsRow);

    auto* closeButton = new QPushButton("Close", this);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::reject);
    layout->addLayout(createDialogButtonRow(nullptr, closeButton));

    connect(addButton, &QPushButton::clicked, this, [this]() {
        EngineEditorDialog dialog(tempo::engine::EngineDefinition{}, this);
        if (dialog.exec() != QDialog::Accepted) {
            return;
        }
        engines_.push_back(dialog.definition());
        modified_ = true;
        lastChangeMessage_ = "Engine added";
        refreshList();
        listWidget_->setCurrentRow(listWidget_->count() - 1);
    });
    connect(editButton, &QPushButton::clicked, this, [this]() {
        const int row = listWidget_->currentRow();
        if (row < 0 || row >= static_cast<int>(engines_.size())) {
            return;
        }
        EngineEditorDialog dialog(engines_[static_cast<std::size_t>(row)], this);
        if (dialog.exec() != QDialog::Accepted) {
            return;
        }
        engines_[static_cast<std::size_t>(row)] = dialog.definition();
        modified_ = true;
        lastChangeMessage_ = "Engine updated";
        refreshList();
        listWidget_->setCurrentRow(row);
    });
    const auto updateButtons = [this, editButton, removeButton]() {
        editButton->setEnabled(listWidget_->currentRow() >= 0);
        removeButton->setEnabled(listWidget_->currentRow() >= 0);
    };
    connect(listWidget_, &QListWidget::currentRowChanged, this, updateButtons);
    connect(listWidget_, &QListWidget::itemDoubleClicked, editButton, &QPushButton::click);
    updateButtons();
    connect(removeButton, &QPushButton::clicked, this, [this]() {
        const int row = listWidget_->currentRow();
        if (row < 0 || row >= static_cast<int>(engines_.size())) {
            return;
        }
        engines_.erase(engines_.begin() + row);
        modified_ = true;
        lastChangeMessage_ = "Engine removed";
        refreshList();
    });

    refreshList();
    polishDialogControls(this);
    fitDialogToScreen(this, QSize(480, 420));
}

const std::vector<tempo::engine::EngineDefinition>& EngineManagerDialog::engines() const {
    return engines_;
}

bool EngineManagerDialog::wasModified() const {
    return modified_;
}

QString EngineManagerDialog::lastChangeMessage() const {
    return lastChangeMessage_;
}

void EngineManagerDialog::refreshList() {
    listWidget_->clear();
    for (const tempo::engine::EngineDefinition& engine : engines_) {
        const QString title = QString::fromStdString(engine.name.empty() ? engine.detectedName : engine.name);
        listWidget_->addItem(title.isEmpty() ? "Unnamed Engine" : title);
    }
}

}  // namespace tempo::gui
