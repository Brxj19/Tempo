#pragma once

#include <QString>

class QWidget;

namespace tempo::gui {

/// Asks where to save a PGN file. The path ends with ".pgn", and is empty when the user wants no file.
[[nodiscard]] QString askForPgnPath(QWidget* parent, const QString& title, const QString& suggestion = {});

/// The chosen path with ".pgn" at the end. The file dialog has asked about the name as it was typed, so this asks
/// again when the longer name belongs to a file that is there already. Empty when that file has to stay.
[[nodiscard]] QString withPgnSuffix(QWidget* parent, const QString& chosen);

}  // namespace tempo::gui
