// Which engine to play against: the list is the one that the desktop app keeps.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "core/expected.hpp"
#include "engine/option.hpp"

namespace tempo::tui {

[[nodiscard]] std::string engineTitle(const tempo::engine::EngineDefinition& engine);

class EngineChoice {
public:
    EngineChoice();  // reads the list

    // The UCI engines of the list. CECP engines can't analyse without an end yet, so they are left out.
    [[nodiscard]] std::vector<tempo::engine::EngineDefinition> engines() const;
    [[nodiscard]] const std::string& listProblem() const { return listProblem_; }

    // The one used last, else the first in the list, else one that is installed on this computer
    [[nodiscard]] std::optional<tempo::engine::EngineDefinition> preferred() const;
    void remember(const tempo::engine::EngineDefinition& engine) const;

    // Checks that the program can be started, without starting it
    [[nodiscard]] static tempo::core::Expected<tempo::engine::EngineDefinition, std::string> fromPath(
        const std::string& path);
    // Adds an engine to the list, or gives back the one that is there already
    [[nodiscard]] tempo::core::Expected<tempo::engine::EngineDefinition, std::string> add(const std::string& path);

private:
    std::vector<tempo::engine::EngineDefinition> all_;
    std::string listProblem_;
};

}  // namespace tempo::tui
