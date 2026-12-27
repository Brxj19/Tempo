#pragma once

#include <memory>

#include <QSettings>

namespace tempo::engine {

/// The settings that the desktop app and the terminal app share. The engine list is a file beside them.
/// Settings of older versions, which were stored under another name, are copied once.
[[nodiscard]] std::unique_ptr<QSettings> openSettings();

}  // namespace tempo::engine
