#include <cstdlib>

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QPainter>

#include "core/board.hpp"
#include "core/variant.hpp"
#include "gui/board/board_theme_registry.hpp"
#include "gui/board/board_widget.hpp"

namespace {

tempo::core::Board sampleBoard() {
    const auto board = tempo::core::Board::fromFen("r2q1rk1/ppp2ppp/2n2n2/3pp3/2BPP3/2P2N2/PP1N1PPP/R1BQ1RK1 w - - 0 8");
    return board.hasValue() ? board.value() : tempo::core::standardRules().initialBoard();
}

bool renderBoard(
    const QString& outputPath,
    const QString& assetRoot,
    const QString& pieceSetId,
    const QString& boardThemeId) {
    tempo::gui::BoardWidget widget;
    widget.resize(720, 720);
    widget.setAssetRoot(assetRoot);
    widget.setPieceSet(pieceSetId);
    widget.setBoardTheme(boardThemeId);
    widget.setBoard(sampleBoard());
    widget.setLegalMoves(sampleBoard().legalMoves());
    widget.setInteractive(false);
    widget.show();
    qApp->processEvents();

    QImage image(widget.size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    widget.render(&painter);
    painter.end();

    return image.save(outputPath);
}

}  // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    if (argc != 5) {
        return 2;
    }

    const QString outputPath = QString::fromLocal8Bit(argv[1]);
    const QString assetRoot = QString::fromLocal8Bit(argv[2]);
    const QString pieceSetId = QString::fromLocal8Bit(argv[3]);
    const QString boardThemeId = QString::fromLocal8Bit(argv[4]);

    QDir().mkpath(QFileInfo(outputPath).absolutePath());
    return renderBoard(outputPath, assetRoot, pieceSetId, boardThemeId) ? 0 : 1;
}
