#pragma once

#include <QString>
#include <QStringList>

namespace tempo::gui {

[[nodiscard]] QString normalizeAssetRoot(const QString& candidateRoot);
[[nodiscard]] QStringList runtimeAssetRoots(const QString& userAssetRoot = {});

}  // namespace tempo::gui
