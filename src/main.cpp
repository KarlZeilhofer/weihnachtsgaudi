#include <QApplication>
#include <QCoreApplication>
#include <QEventLoop>

#include "Board.h"
#include "GameSettings.h"
#include "OptionsOverlay.h"
#include "PauseOverlay.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Grubmühle Entertainment"));
    QCoreApplication::setApplicationName(QStringLiteral("Weihnachtsgaudi"));
    QApplication::setApplicationDisplayName(QStringLiteral("Weihnachtsgaudi"));

    enum class UiState { Welcome, Running, Paused };

    GameSettings activeSettings = GameSettings::load();
    OptionsOverlay welcomeOverlay(activeSettings);
    welcomeOverlay.hide();
    PauseOverlay pauseOverlay;
    pauseOverlay.hide();

    Board *board = nullptr;
    UiState state = UiState::Welcome;

    auto cleanupBoard = [&]() {
        if (!board)
            return;
        board->hide();
        board->deleteLater();
        board = nullptr;
    };

    auto showWelcomeScreen = [&]() {
        state = UiState::Welcome;
        welcomeOverlay.setSettings(activeSettings);
        welcomeOverlay.showFullScreen();
        welcomeOverlay.raise();
        welcomeOverlay.activateWindow();
        welcomeOverlay.setFocus();
    };

    auto startGame = [&](const GameSettings &gs) {
        activeSettings = gs;
        activeSettings.save();

        cleanupBoard();

        board = new Board(activeSettings);
        board->setWindowTitle(QStringLiteral("Weihnachtsgaudi"));

        QObject::connect(board, &Board::pauseRequested, [&]() {
            if (!board || state != UiState::Running)
                return;
            state = UiState::Paused;
            pauseOverlay.showFullScreen();
            pauseOverlay.raise();
            pauseOverlay.activateWindow();
            pauseOverlay.setFocus();
        });

        QObject::connect(board, &Board::roundEnded, [&]() {
            pauseOverlay.hide();
            cleanupBoard();
            showWelcomeScreen();
        });

        board->showFullScreen();
        board->setFocus();
        state = UiState::Running;
    };

    QObject::connect(&welcomeOverlay, &OptionsOverlay::accepted, [&](const GameSettings &gs) {
        welcomeOverlay.hide();
        startGame(gs);
    });

    QObject::connect(&welcomeOverlay, &OptionsOverlay::rejected, [&] {
        if (state == UiState::Welcome)
            qApp->quit();
    });

    QObject::connect(&pauseOverlay, &PauseOverlay::resumeRequested, [&]() {
        if (!board || state != UiState::Paused)
            return;
        pauseOverlay.hide();
        state = UiState::Running;
        board->resumeGame();
        board->showFullScreen();
        board->setFocus();
    });

    QObject::connect(&pauseOverlay, &PauseOverlay::quitToMenuRequested, [&]() {
        if (state != UiState::Paused)
            return;
        pauseOverlay.hide();
        cleanupBoard();
        showWelcomeScreen();
    });

    showWelcomeScreen();

    return app.exec();
}
