#pragma once

#include <memory>

#include <QString>

#include "engine/engine.hpp"
#include "engine/option.hpp"
#include "gui/types.hpp"

namespace tempo::gui {

[[nodiscard]] std::unique_ptr<tempo::engine::Engine> createEngineInstance(
    const tempo::engine::EngineDefinition& definition);
/// One line for a text field; arguments with spaces are put in quotes.
[[nodiscard]] QString argumentsToText(const std::vector<std::string>& arguments);
[[nodiscard]] std::vector<std::string> argumentsFromText(const QString& text);
[[nodiscard]] QString formatScore(const tempo::engine::SearchScore& score);
[[nodiscard]] QString pvToSan(
    const tempo::core::Board& board,
    const std::vector<tempo::core::Move>& pv);
[[nodiscard]] EngineOutputLine makeEngineOutputLine(
    const QString& source,
    bool analysis,
    const tempo::core::Board& position,
    const tempo::engine::SearchInfo& info);

}  // namespace tempo::gui
