#pragma once

#include <atomic>

#include <QObject>

#include "gui/types.hpp"

namespace tempo::gui {

/// Lets an engine look at every position of a game for a short time, or only at positions beside a game.
class ReviewWorker : public QObject {
    Q_OBJECT

public:
    explicit ReviewWorker(QObject* parent = nullptr);

    /// Ends the review that runs, if any, and gives the number for the next one. For any thread.
    quint64 beginNext();

signals:
    void positionReviewed(quint64 reviewId, int ply, const tempo::gui::ReviewedPosition& position);
    void variationReviewed(quint64 reviewId, int node, const tempo::gui::ReviewedPosition& position);
    void failed(quint64 reviewId, const QString& message);

public slots:
    void review(const tempo::gui::ReviewRequest& request);

private:
    std::atomic<quint64> newestId_{0};
};

}  // namespace tempo::gui
