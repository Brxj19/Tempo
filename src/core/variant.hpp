#pragma once

#include <memory>
#include <string>
#include <vector>

#include "core/board.hpp"

namespace tempo::core {

class VariantRules {
public:
    virtual ~VariantRules() = default;

    [[nodiscard]] virtual std::string name() const = 0;
    [[nodiscard]] virtual Board initialBoard() const = 0;
    [[nodiscard]] virtual bool isCastlingMove(const Board& board, Move move) const = 0;
    [[nodiscard]] virtual std::vector<Move> generatePseudoLegal(const Board& board) const = 0;
};

class StandardRules final : public VariantRules {
public:
    [[nodiscard]] std::string name() const override;
    [[nodiscard]] Board initialBoard() const override;
    [[nodiscard]] bool isCastlingMove(const Board& board, Move move) const override;
    [[nodiscard]] std::vector<Move> generatePseudoLegal(const Board& board) const override;
};

class Chess960Rules final : public VariantRules {
public:
    explicit Chess960Rules(int startingPosition);

    [[nodiscard]] int startingPosition() const;
    [[nodiscard]] std::string name() const override;
    [[nodiscard]] Board initialBoard() const override;
    [[nodiscard]] bool isCastlingMove(const Board& board, Move move) const override;
    [[nodiscard]] std::vector<Move> generatePseudoLegal(const Board& board) const override;

private:
    int startingPosition_ = 518;
};

[[nodiscard]] const VariantRules& standardRules();

}  // namespace tempo::core
