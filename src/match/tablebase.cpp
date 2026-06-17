#include "match/tablebase.hpp"

#include <cstdint>

#if defined(TEMPO_WITH_SYZYGY)
#include "tbprobe.h"
#endif

namespace tempo::match {
namespace {

#if defined(TEMPO_WITH_SYZYGY)
class SyzygyTablebaseProber final : public TablebaseProber {
public:
    explicit SyzygyTablebaseProber(std::string path)
        : path_(std::move(path)) {
        initialized_ = tb_init(path_.c_str());
    }

    ~SyzygyTablebaseProber() override {
        if (initialized_) {
            tb_free();
        }
    }

    [[nodiscard]] std::optional<TablebaseWdl> probeWdl(
        const tempo::core::Board& board) const override {
        if (!initialized_ ||
            board.castlingRights() != tempo::core::CastlingRights::None ||
            board.halfmoveClock() != 0) {
            return std::nullopt;
        }

        std::uint64_t white = 0;
        std::uint64_t black = 0;
        std::uint64_t kings = 0;
        std::uint64_t queens = 0;
        std::uint64_t rooks = 0;
        std::uint64_t bishops = 0;
        std::uint64_t knights = 0;
        std::uint64_t pawns = 0;

        for (int index = 0; index < 64; ++index) {
            const auto square = static_cast<tempo::core::Square>(index);
            const tempo::core::Piece piece = board.pieceAt(square);
            if (piece.isNone()) {
                continue;
            }

            const std::uint64_t mask = 1ULL << static_cast<unsigned>(index);
            if (piece.color == tempo::core::Color::White) {
                white |= mask;
            } else {
                black |= mask;
            }

            switch (piece.type) {
            case tempo::core::PieceType::King:
                kings |= mask;
                break;
            case tempo::core::PieceType::Queen:
                queens |= mask;
                break;
            case tempo::core::PieceType::Rook:
                rooks |= mask;
                break;
            case tempo::core::PieceType::Bishop:
                bishops |= mask;
                break;
            case tempo::core::PieceType::Knight:
                knights |= mask;
                break;
            case tempo::core::PieceType::Pawn:
                pawns |= mask;
                break;
            case tempo::core::PieceType::None:
                break;
            }
        }

        const unsigned ep = board.enPassantSquare().has_value()
            ? static_cast<unsigned>(tempo::core::squareIndex(*board.enPassantSquare()))
            : 0U;
        const unsigned result = tb_probe_wdl(
            white,
            black,
            kings,
            queens,
            rooks,
            bishops,
            knights,
            pawns,
            0U,
            0U,
            ep,
            board.sideToMove() == tempo::core::Color::White);
        switch (result) {
        case TB_LOSS:
            return TablebaseWdl::Loss;
        case TB_BLESSED_LOSS:
            return TablebaseWdl::BlessedLoss;
        case TB_DRAW:
            return TablebaseWdl::Draw;
        case TB_CURSED_WIN:
            return TablebaseWdl::CursedWin;
        case TB_WIN:
            return TablebaseWdl::Win;
        default:
            return std::nullopt;
        }
    }

    [[nodiscard]] bool initialized() const {
        return initialized_;
    }

private:
    std::string path_;
    bool initialized_ = false;
};
#endif

}  // namespace

int countPieces(const tempo::core::Board& board) {
    int count = 0;
    for (int index = 0; index < 64; ++index) {
        if (!board.pieceAt(static_cast<tempo::core::Square>(index)).isNone()) {
            ++count;
        }
    }
    return count;
}

tempo::core::Expected<std::shared_ptr<TablebaseProber>, std::string>
createSyzygyTablebaseProber(std::string_view path) {
#if defined(TEMPO_WITH_SYZYGY)
    if (path.empty()) {
        return std::string("Syzygy tablebase path is empty");
    }

    auto prober = std::make_shared<SyzygyTablebaseProber>(std::string(path));
    if (!prober->initialized()) {
        return std::string("Failed to initialize Syzygy tablebase path");
    }
    return prober;
#else
    static_cast<void>(path);
    return std::string("Tempo was built without Syzygy support");
#endif
}

}  // namespace tempo::match
