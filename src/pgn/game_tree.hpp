#pragma once

#include <optional>
#include <string>
#include <vector>

#include "core/board.hpp"
#include "match/game.hpp"
#include "pgn/opening_names.hpp"
#include "pgn/pgn.hpp"

namespace tempo::pgn {

/// A game together with other moves that were tried in it. Every position is a node. The first child of a node is
/// the move that goes on from there, the others are alternatives to it. The game itself is the line of first
/// children up to gameLength(); what follows its last move was only tried and doesn't belong to it.
class GameTree {
public:
    static constexpr int kStart = 0;

    struct Node {
        int parent = -1;
        /// The number of moves up to this position.
        int ply = 0;
        tempo::core::Move move;
        std::string san;
        tempo::core::Board board;
        std::vector<int> children;
        std::vector<int> nags;
        std::vector<std::string> leadingComments;
        std::vector<std::string> comments;
        bool removed = false;
    };

    GameTree();
    explicit GameTree(const tempo::core::Board& start);

    /// Makes these moves the game. What was tried stays wherever the moves before it are still the same.
    void setGame(const tempo::core::Board& start, const std::vector<tempo::match::MoveRecord>& moves);

    [[nodiscard]] const Node& node(int id) const;
    [[nodiscard]] int gameLength() const;
    /// The position of the game after this many moves. A number that is too large gives the last one.
    [[nodiscard]] int gameNode(int ply) const;
    [[nodiscard]] int lastGameNode() const;
    [[nodiscard]] bool inGame(int id) const;
    /// The last position of the game on the way to this node.
    [[nodiscard]] int gameNodeBefore(int id) const;
    /// The first tried move on the way to this node, which must not be in the game.
    [[nodiscard]] int variationStart(int id) const;
    /// Where the line through this node ends: at the last move of the game, or of the variation.
    [[nodiscard]] int lineEnd(int id) const;
    /// The move that goes on from here.
    [[nodiscard]] std::optional<int> next(int id) const;
    /// The moves that lead to this position.
    [[nodiscard]] std::vector<tempo::core::Move> movesTo(int id) const;
    [[nodiscard]] std::optional<OpeningName> opening(int id) const;
    /// This node, or the last one before it that still exists.
    [[nodiscard]] int existing(int id) const;
    [[nodiscard]] std::vector<int> triedNodes() const;

    /// Plays a legal move from this position, and gives the node that it leads to. The node can exist already.
    int add(int parent, const tempo::core::Move& move);
    /// Takes a tried move away with everything after it, and gives the position before it.
    int remove(int id);
    /// Makes the line through this node the game, to its end. The old moves stay as a variation.
    void makeGame(int id);
    void setComments(int id, std::vector<std::string> comments);
    void setNags(int id, std::vector<int> nags);

    /// Adds the variations, comments and marks of a file, whose main line is the game of this tree already.
    void addVariations(const ImportedVariation& mainline);
    /// Puts what was tried into a game with the same moves, in the place of the variations that it has.
    void writeVariations(ImportedVariation& mainline) const;
    /// Adds the comments and marks of the game's own moves to those that they have in this game with the same moves.
    void writeNotes(ImportedVariation& mainline) const;

private:
    Node& at(int id);
    void discard(int id);
    void addVariation(int parent, const ImportedVariation& variation);
    [[nodiscard]] ImportedMoveNode exported(int id) const;
    [[nodiscard]] ImportedVariation variationFrom(int id) const;
    /// The line that goes on from here, with its variations.
    void exportAfter(int id, std::vector<ImportedMoveNode>& moves) const;

    std::vector<Node> nodes_;
    int gameLength_ = 0;
};

}  // namespace tempo::pgn
