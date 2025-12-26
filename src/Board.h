#pragma once

#include "GameSettings.h"

#include <QWidget>
#include <QVector>
#include <QPoint>
#include <QTimer>
#include <QElapsedTimer>
#include <QColor>
#include <QString>
#include <array>

class QResizeEvent;
class QPainter;

class Board : public QWidget
{
    Q_OBJECT

public:
    explicit Board(const GameSettings &settings, QWidget *parent = nullptr);
    GameSettings boardSettings() const { return m_settings; }
    void pauseGame();
    void resumeGame();

protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void updateGame();

private:
    struct Snake;
    enum class Direction { Left, Right, Up, Down };

    void startGame();
    void placeFood();
    void respawnSnake(int playerIndex);
    Direction directionTowardsCenter(const QPoint &pos) const;
    QPoint directionDelta(Direction dir) const;
    bool isInsideBoard(const QPoint &pos) const;
    void applyCurrentSpeed();
    void accelerate();
    void drawHud(QPainter &painter) const;
    bool updateSpeedLevel();
    void initSnakes();
    bool handleDirectionChange(int playerIndex, Direction requested);
    bool willCollideWithSnake(int playerIndex,
                              const QPoint &nextHead,
                              bool grow,
                              const std::array<bool, 2> &growStates,
                              QString *reason) const;
    bool processStep(const std::array<bool, 2> &moving);
    void updateBoostState(qint64 deltaMs);
    void handleBoostRequest(int playerIndex, Direction requested, int key);
    void stopBoost(int playerIndex, int key);
    bool handleLifeLoss(int playerIndex);
    void grantExtraLifeIfNeeded(Snake &snake);
    double currentCellsPerSecond() const;
    bool occupiesCell(const QPoint &pos) const;
    static bool isOpposite(Direction a, Direction b);
    void finishRound(int winnerIndex, bool tie);
    void recordHighScore(const QString &name, int score);

signals:
    void pauseRequested();
    void roundEnded();

private:
    static constexpr int DOT_SIZE = 15;
    static constexpr int FRAME_INTERVAL_MS = 33;
    static constexpr int MIN_DELAY_MS = 40;
    static constexpr int DEFAULT_WIDTH = 900;
    static constexpr int DEFAULT_HEIGHT = 600;
    static constexpr int INITIAL_LENGTH = 4;
    static constexpr int STARTING_LIVES = 7;
    static constexpr int EXTRA_LIFE_SCORE = 100;

    struct Snake {
        QVector<QPoint> segments;
        Direction direction;
        bool alive;
        int score;
        int lives;
        int nextExtraLifeScore;
        QColor color;
        QString label;
        QString deathReason;
        double boostCharge;
        bool boosting;
        int boostKey;
        QString baseName;
    };

    GameSettings m_settings;
    std::array<Snake, 2> m_snakes;
    QPoint m_food;
    bool m_inGame;
    QTimer m_timer;
    int m_boardWidth;
    int m_boardHeight;
    int m_currentDelay;
    int m_speedLevel;
    QElapsedTimer m_runTimer;
    QString m_roundSummary;
    int m_lastWinner;
    qint64 m_lastUpdateMs;
    bool m_wrapAround;
    int m_baseDelayMs;
    double m_speedFactor;
    int m_speedIntervalMs;
    int m_boostRechargeMs;
    int m_boostDrainMs;
    bool m_paused = false;
    qint64 m_moveAccumulatorMs = 0;
};
