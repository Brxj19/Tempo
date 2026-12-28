#pragma once

#include <optional>
#include <vector>

#include <QWidget>

#include "core/board.hpp"
#include "gui/types.hpp"

namespace tempo::gui {

/// The best lines of the engines: a score each, and the moves with small pieces. Lines of different engines
/// have the name of the engine above them.
class EngineLines : public QWidget {
    Q_OBJECT

public:
    explicit EngineLines(QWidget* parent = nullptr);

    void clear();
    /// `board` is the position that the line starts from. Without it the moves have no numbers.
    void setLine(const EngineOutputLine& line, const std::optional<tempo::core::Board>& board);
    void setNamesShown(bool shown);
    [[nodiscard]] int count() const;
    /// "+1.3  4... exd4 5. O-O", a line for each.
    [[nodiscard]] QString plainText() const;

    [[nodiscard]] QSize sizeHint() const override;
    [[nodiscard]] QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    struct Row {
        QString source;
        int multiPv = 1;
        QString details;
        QString score;
        bool whiteBetter = true;
        QString moves;
    };

    [[nodiscard]] int rowHeight() const;
    [[nodiscard]] int nameHeight() const;
    /// The row is the first one of its engine.
    [[nodiscard]] bool startsEngine(std::size_t row) const;

    std::vector<Row> rows_;
    bool namesShown_ = false;
};

/// "Depth 22 · 1.3M positions per second"
[[nodiscard]] QString searchDetails(const EngineOutputLine& line);
/// 950, "12k" or "4.5M", for numbers that change too fast to read in full.
[[nodiscard]] QString compactNumber(quint64 value);

}  // namespace tempo::gui
