#include "pgn/game_tree.hpp"

#include <algorithm>
#include <utility>

#include "core/notation.hpp"
#include "core/variant.hpp"

namespace tempo::pgn {

GameTree::GameTree() : GameTree(tempo::core::standardRules().initialBoard()) {}

GameTree::GameTree(const tempo::core::Board& start) {
    Node root;
    root.board = start;
    nodes_.push_back(std::move(root));
}

void GameTree::setGame(const tempo::core::Board& start, const std::vector<tempo::match::MoveRecord>& moves) {
    if (start.zobrist() != node(kStart).board.zobrist() || start.toFen() != node(kStart).board.toFen()) {
        *this = GameTree(start);
    }
    int current = kStart;
    for (int ply = 0; ply < static_cast<int>(moves.size()); ++ply) {
        const tempo::core::Move& move = moves[static_cast<std::size_t>(ply)].move;
        if (ply < gameLength_) {
            const int known = node(current).children.front();
            if (node(known).move == move) {
                current = known;
                continue;
            }
            discard(known);
        }
        gameLength_ = ply + 1;
        const int added = add(current, move);
        std::vector<int>& children = at(current).children;
        const auto found = std::find(children.begin(), children.end(), added);
        std::rotate(children.begin(), found, found + 1);
        current = added;
    }
    if (static_cast<int>(moves.size()) < gameLength_) {
        discard(node(current).children.front());
        gameLength_ = static_cast<int>(moves.size());
    }
}

const GameTree::Node& GameTree::node(int id) const {
    return nodes_[static_cast<std::size_t>(id)];
}

GameTree::Node& GameTree::at(int id) {
    return nodes_[static_cast<std::size_t>(id)];
}

int GameTree::gameLength() const {
    return gameLength_;
}

int GameTree::gameNode(int ply) const {
    int current = kStart;
    for (int index = 0; index < std::min(ply, gameLength_); ++index) {
        current = node(current).children.front();
    }
    return current;
}

int GameTree::lastGameNode() const {
    return gameNode(gameLength_);
}

bool GameTree::inGame(int id) const {
    return node(id).ply <= gameLength_ && gameNode(node(id).ply) == id;
}

int GameTree::gameNodeBefore(int id) const {
    while (!inGame(id)) {
        id = node(id).parent;
    }
    return id;
}

int GameTree::variationStart(int id) const {
    while (!inGame(node(id).parent)) {
        id = node(id).parent;
    }
    return id;
}

int GameTree::lineEnd(int id) const {
    if (inGame(id) && node(id).ply < gameLength_) {
        return lastGameNode();
    }
    while (const auto following = next(id)) {
        id = *following;
    }
    return id;
}

std::optional<int> GameTree::next(int id) const {
    const std::vector<int>& children = node(id).children;
    return children.empty() ? std::nullopt : std::optional<int>(children.front());
}

std::vector<tempo::core::Move> GameTree::movesTo(int id) const {
    std::vector<tempo::core::Move> moves;
    for (; id != kStart; id = node(id).parent) {
        moves.push_back(node(id).move);
    }
    std::reverse(moves.begin(), moves.end());
    return moves;
}

std::optional<OpeningName> GameTree::opening(int id) const {
    for (; id >= 0; id = node(id).parent) {
        if (const auto name = openingNameAt(node(id).board)) {
            return name;
        }
    }
    return std::nullopt;
}

int GameTree::existing(int id) const {
    if (id < 0 || id >= static_cast<int>(nodes_.size())) {
        return kStart;
    }
    while (node(id).removed) {
        id = node(id).parent;
    }
    return id;
}

std::vector<int> GameTree::triedNodes() const {
    std::vector<int> tried;
    for (int id = 0; id < static_cast<int>(nodes_.size()); ++id) {
        if (!node(id).removed && !inGame(id)) {
            tried.push_back(id);
        }
    }
    return tried;
}

int GameTree::add(int parent, const tempo::core::Move& move) {
    for (const int child : node(parent).children) {
        if (node(child).move == move) {
            return child;
        }
    }
    Node added;
    added.parent = parent;
    added.ply = node(parent).ply + 1;
    added.move = move;
    added.san = tempo::core::moveToSan(move, node(parent).board);
    added.board = node(parent).board;
    added.board.makeMove(move);
    const int id = static_cast<int>(nodes_.size());
    nodes_.push_back(std::move(added));
    at(parent).children.push_back(id);
    return id;
}

int GameTree::remove(int id) {
    const int parent = node(id).parent;
    discard(id);
    return parent;
}

void GameTree::discard(int id) {
    std::vector<int>& siblings = at(node(id).parent).children;
    siblings.erase(std::find(siblings.begin(), siblings.end(), id));
    // The nodes keep their numbers, so that a number never means another position later.
    std::vector<int> open{id};
    while (!open.empty()) {
        Node& removed = at(open.back());
        open.pop_back();
        removed.removed = true;
        open.insert(open.end(), removed.children.begin(), removed.children.end());
    }
}

void GameTree::makeGame(int id) {
    for (int current = id; current != kStart; current = node(current).parent) {
        std::vector<int>& children = at(node(current).parent).children;
        const auto found = std::find(children.begin(), children.end(), current);
        std::rotate(children.begin(), found, found + 1);
    }
    while (const auto following = next(id)) {
        id = *following;
    }
    gameLength_ = node(id).ply;
}

void GameTree::setComments(int id, std::vector<std::string> comments) {
    at(id).comments = std::move(comments);
}

void GameTree::setNags(int id, std::vector<int> nags) {
    at(id).nags = std::move(nags);
}

void GameTree::addVariations(const ImportedVariation& mainline) {
    int parent = kStart;
    at(kStart).comments = mainline.leadingComments;
    for (const ImportedMoveNode& move : mainline.moves) {
        for (const ImportedVariation& variation : move.variations) {
            addVariation(parent, variation);
        }
        parent = add(parent, move.move);
        at(parent).nags = move.nags;
        at(parent).comments = move.comments;
    }
}

void GameTree::addVariation(int parent, const ImportedVariation& variation) {
    for (const ImportedMoveNode& move : variation.moves) {
        const int id = add(parent, move.move);
        if (!inGame(id)) {
            at(id).nags = move.nags;
            at(id).comments = move.comments;
            if (&move == &variation.moves.front()) {
                at(id).leadingComments = variation.leadingComments;
            }
        }
        for (const ImportedVariation& other : move.variations) {
            addVariation(parent, other);
        }
        parent = id;
    }
}

void GameTree::writeVariations(ImportedVariation& mainline) const {
    int parent = kStart;
    for (ImportedMoveNode& move : mainline.moves) {
        move.variations.clear();
        const std::vector<int>& children = node(parent).children;
        for (std::size_t index = 1; index < children.size(); ++index) {
            move.variations.push_back(variationFrom(children[index]));
        }
        parent = children.front();
    }
    if (!node(parent).children.empty() && !mainline.moves.empty()) {
        // Moves after the end of the game. A file can hold them only as another way to play the last move,
        // so that move is written again. Reading it puts them back in their place.
        ImportedVariation after;
        after.moves.push_back(exported(parent));
        exportAfter(parent, after.moves);
        mainline.moves.back().variations.push_back(std::move(after));
    }
}

void GameTree::writeNotes(ImportedVariation& mainline) const {
    const auto addComments = [](std::vector<std::string>& comments, const std::vector<std::string>& more) {
        comments.insert(comments.end(), more.begin(), more.end());
    };
    int current = kStart;
    addComments(mainline.leadingComments, node(current).comments);
    for (ImportedMoveNode& move : mainline.moves) {
        current = node(current).children.front();
        move.nags = node(current).nags;
        addComments(move.comments, node(current).comments);
    }
}

ImportedMoveNode GameTree::exported(int id) const {
    const Node& source = node(id);
    ImportedMoveNode move;
    move.move = source.move;
    move.san = source.san;
    move.nags = source.nags;
    move.comments = source.comments;
    return move;
}

ImportedVariation GameTree::variationFrom(int id) const {
    ImportedVariation variation;
    variation.leadingComments = node(id).leadingComments;
    variation.moves.push_back(exported(id));
    exportAfter(id, variation.moves);
    return variation;
}

void GameTree::exportAfter(int id, std::vector<ImportedMoveNode>& moves) const {
    while (!node(id).children.empty()) {
        const std::vector<int>& children = node(id).children;
        ImportedMoveNode move = exported(children.front());
        for (std::size_t index = 1; index < children.size(); ++index) {
            move.variations.push_back(variationFrom(children[index]));
        }
        moves.push_back(std::move(move));
        id = children.front();
    }
}

}  // namespace tempo::pgn
