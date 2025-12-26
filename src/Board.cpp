#include "Board.h"

#include <QPainter>
#include <QKeyEvent>
#include <QRandomGenerator>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QScreen>
#include <QResizeEvent>
#include <QRadialGradient>
#include <QLinearGradient>
#include <QSettings>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace {
QPoint randomGridPoint(int width, int height, int cellSize)
{
    const int cellsX = width / cellSize;
    const int cellsY = height / cellSize;
    const int xIndex = QRandomGenerator::global()->bounded(cellsX);
    const int yIndex = QRandomGenerator::global()->bounded(cellsY);
    return QPoint(xIndex * cellSize, yIndex * cellSize);
}
}

Board::Board(const GameSettings &settings, QWidget *parent)
    : QWidget(parent)
    , m_settings(settings)
    , m_inGame(false)
    , m_boardWidth(DEFAULT_WIDTH - (DEFAULT_WIDTH % DOT_SIZE))
    , m_boardHeight(DEFAULT_HEIGHT - (DEFAULT_HEIGHT % DOT_SIZE))
    , m_currentDelay(0)
    , m_speedLevel(0)
    , m_roundSummary()
    , m_lastWinner(-1)
    , m_lastUpdateMs(0)
    , m_wrapAround(settings.wrapAround)
    , m_baseDelayMs(0)
    , m_speedFactor(0.95)
    , m_speedIntervalMs(5000)
    , m_boostRechargeMs(30000)
    , m_boostDrainMs(1000)
{
    if (const QScreen *screen = QGuiApplication::primaryScreen()) {
        const QSize screenSize = screen->geometry().size();
        const int alignedWidth = screenSize.width() - (screenSize.width() % DOT_SIZE);
        const int alignedHeight = screenSize.height() - (screenSize.height() % DOT_SIZE);
        if (alignedWidth > 0 && alignedHeight > 0) {
            m_boardWidth = alignedWidth;
            m_boardHeight = alignedHeight;
        }
    }

    resize(m_boardWidth, m_boardHeight);
    setFocusPolicy(Qt::StrongFocus);

    const double safeSpeed = std::max(1.0, settings.startSpeed);
    const int derivedDelay = static_cast<int>(std::round(1000.0 / safeSpeed));
    m_baseDelayMs = std::max(MIN_DELAY_MS, derivedDelay);
    m_currentDelay = m_baseDelayMs;

    const double percent = std::clamp(settings.speedIncreasePercent, 0.0, 50.0);
    m_speedFactor = std::clamp(1.0 - percent / 100.0, 0.5, 0.99);
    m_speedIntervalMs =
        std::max(200, static_cast<int>(std::round(settings.speedIncreaseIntervalSeconds * 1000.0)));

    m_boostRechargeMs =
        std::max(200, static_cast<int>(std::round(settings.boostRechargeSeconds * 1000.0)));
    m_boostDrainMs =
        std::max(100, static_cast<int>(std::round(settings.boostConsumeSeconds * 1000.0)));

    connect(&m_timer, &QTimer::timeout, this, &Board::updateGame);
    m_timer.setInterval(FRAME_INTERVAL_MS);

    startGame();
}

void Board::startGame()
{
    m_inGame = true;
    m_paused = false;
    m_snakes = {};
    initSnakes();
    m_currentDelay = m_baseDelayMs;
    m_speedLevel = 0;
    m_runTimer.start();
    m_roundSummary.clear();
    m_lastWinner = -1;
    m_lastUpdateMs = 0;
    m_moveAccumulatorMs = 0;
    placeFood();
    applyCurrentSpeed();
}

void Board::paintEvent(QPaintEvent *event)
{
    QWidget::paintEvent(event);

    QPainter painter(this);
    painter.fillRect(rect(), QColor(30, 30, 30));

    painter.setRenderHint(QPainter::Antialiasing, true);

    painter.setPen(QColor(60, 60, 60));
    for (int x = 0; x <= m_boardWidth; x += DOT_SIZE) {
        painter.drawLine(x, 0, x, m_boardHeight);
    }
    for (int y = 0; y <= m_boardHeight; y += DOT_SIZE) {
        painter.drawLine(0, y, m_boardWidth, y);
    }

    if (!m_wrapAround) {
        painter.setPen(QPen(QColor(200, 220, 255, 180), 4));
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(QRect(2, 2, m_boardWidth - 4, m_boardHeight - 4));
    }

    const auto drawGlowCell = [&](const QPoint &pos, const QColor &color) {
        painter.save();
        painter.setPen(Qt::NoPen);

        QRectF cellRect(QPointF(pos), QSizeF(DOT_SIZE, DOT_SIZE));
        QPointF center = cellRect.center();
        const qreal radius = DOT_SIZE * 1.3;

        QRadialGradient gradient(center, radius);
        QColor inner = color;
        inner.setAlpha(255);
        QColor mid = color.lighter(120);
        mid.setAlpha(160);
        QColor outer = color;
        outer.setAlpha(0);

        gradient.setColorAt(0.0, inner);
        gradient.setColorAt(0.6, mid);
        gradient.setColorAt(1.0, outer);

        painter.setBrush(gradient);
        painter.drawEllipse(center, radius, radius);
        painter.restore();

        painter.save();
        painter.setBrush(color);
        QColor outline = color.lighter(170);
        outline.setAlpha(200);
        painter.setPen(QPen(outline, 1));
        painter.drawRoundedRect(cellRect.adjusted(1, 1, -1, -1), 4, 4);
        painter.restore();
    };

    const QColor foodColor(255, 140, 0);
    drawGlowCell(m_food, foodColor);

    for (const Snake &snake : m_snakes) {
        if (!snake.alive)
            continue;
        for (const QPoint &dot : snake.segments) {
            drawGlowCell(dot, snake.color);
        }
    }

    if (!m_inGame) {
        painter.save();
        painter.setBrush(QColor(0, 0, 0, 200));
        painter.setPen(Qt::NoPen);
        painter.drawRect(rect());
        painter.restore();

        const QString headline = m_roundSummary.isEmpty() ? QStringLiteral("Runde beendet") : m_roundSummary;

        painter.setPen(Qt::white);
        QFont headingFont = painter.font();
        headingFont.setPointSize(40);
        headingFont.setBold(true);
        painter.setFont(headingFont);
        QRect headingRect(0, height() * 0.08, width(), height() * 0.15);
        painter.drawText(headingRect, Qt::AlignHCenter | Qt::AlignVCenter, headline);

        const auto statusText = [](const Snake &snake) {
            if (snake.alive)
                return QStringLiteral("Lebt noch");
            return snake.deathReason.isEmpty() ? QStringLiteral("Ausgeschieden") : snake.deathReason;
        };

        const int panelTop = static_cast<int>(height() * 0.3);
        const int panelHeight = static_cast<int>(height() * 0.45);
        const QRect leftRect(0, panelTop, width() / 2, panelHeight);
        const QRect rightRect(width() / 2, panelTop, width() / 2, panelHeight);
        const bool isTie = (m_lastWinner == -1);

        const auto drawPlayerPanel = [&](int index, const QRect &area) {
            if (index < 0 || index >= static_cast<int>(m_snakes.size()))
                return;

            const Snake &snake = m_snakes[index];
            painter.save();

            QRect panel = area.adjusted(24, 0, -24, -24);
            QLinearGradient gradient(panel.topLeft(), panel.bottomRight());
            const bool isWinner = (!isTie && m_lastWinner == index);
            QColor base;
            if (isTie) {
                base = QColor(120, 120, 120);
            } else if (isWinner) {
                base = QColor(60, 210, 140);
            } else {
                base = QColor(220, 70, 70);
            }
            base.setAlpha(200);
            gradient.setColorAt(0.0, base.lighter(140));
            gradient.setColorAt(1.0, base.darker(200));
            painter.setBrush(gradient);
            QColor border = isTie ? QColor(180, 180, 180) : (isWinner ? QColor(80, 255, 150) : QColor(255, 110, 110));
            painter.setPen(QPen(border, isWinner ? 5 : 3));
            painter.drawRoundedRect(panel, 18, 18);

            QRect inner = panel.adjusted(20, 20, -20, -20);
            const int nameHeight = static_cast<int>(inner.height() * 0.28);
            const int scoreHeight = static_cast<int>(inner.height() * 0.32);
            QRect nameArea(inner.left(), inner.top(), inner.width(), nameHeight);
            QRect scoreArea(inner.left(), nameArea.bottom(), inner.width(), scoreHeight);
            QRect statusArea(inner.left(), scoreArea.bottom(), inner.width(), inner.bottom() - scoreArea.bottom());

            QFont nameFont = painter.font();
            nameFont.setPointSize(26);
            nameFont.setBold(true);
            painter.setFont(nameFont);
            painter.setPen(Qt::white);
            painter.drawText(nameArea, Qt::AlignCenter, snake.label);

            QFont scoreFont = painter.font();
            scoreFont.setPointSize(34);
            scoreFont.setBold(true);
            painter.setFont(scoreFont);
            painter.setPen(Qt::white);
            painter.drawText(scoreArea, Qt::AlignCenter, QStringLiteral("%1 Punkte").arg(snake.score));

            QFont statusFont = painter.font();
            statusFont.setPointSize(18);
            statusFont.setBold(false);
            painter.setFont(statusFont);
            QString status = statusText(snake);

            if (isWinner && !snake.deathReason.isEmpty()) {
                status = snake.deathReason;
            }

            if (isWinner) {
                QFont winnerFont = painter.font();
                winnerFont.setPointSize(30);
                winnerFont.setBold(true);
                painter.setFont(winnerFont);
                QColor glow = QColor(120, 255, 120);
                glow.setAlpha(220);
                painter.setPen(glow);
                painter.drawText(statusArea.adjusted(0, 0, 0, -statusArea.height() / 3),
                                 Qt::AlignCenter,
                                 QStringLiteral("GEWONNEN!"));
                painter.setFont(statusFont);
                painter.setPen(Qt::white);
                painter.drawText(statusArea.adjusted(0, statusArea.height() / 3, 0, 0),
                                 Qt::AlignCenter | Qt::AlignBottom,
                                 status);
            } else {
                painter.setPen(Qt::white);
                painter.drawText(statusArea, Qt::AlignCenter | Qt::AlignBottom, status);
            }

            painter.restore();
        };

        drawPlayerPanel(0, leftRect);
        drawPlayerPanel(1, rightRect);

        painter.setPen(QColor(220, 220, 220));
        QFont hintFont = painter.font();
        hintFont.setPointSize(12);
        painter.setFont(hintFont);
        QRect hintRect(0, height() - 60, width(), 40);
        painter.drawText(hintRect,
                         Qt::AlignCenter,
                         QStringLiteral("Enter / Leertaste: Neue Runde • Esc: Beenden"));
    }

    drawHud(painter);
}

void Board::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        if (m_inGame) {
            pauseGame();
            emit pauseRequested();
        }
        return;
    }

    if (!m_inGame) {
        QWidget::keyPressEvent(event);
        return;
    }

    const auto processInput = [&](int player, Direction dir, int key) {
        const bool changed = handleDirectionChange(player, dir);
        if (!changed)
            handleBoostRequest(player, dir, key);
    };

    switch (event->key()) {
    case Qt::Key_A:
        processInput(0, Direction::Left, event->key());
        break;
    case Qt::Key_D:
        processInput(0, Direction::Right, event->key());
        break;
    case Qt::Key_W:
        processInput(0, Direction::Up, event->key());
        break;
    case Qt::Key_S:
        processInput(0, Direction::Down, event->key());
        break;
    case Qt::Key_Left:
        processInput(1, Direction::Left, event->key());
        break;
    case Qt::Key_Right:
        processInput(1, Direction::Right, event->key());
        break;
    case Qt::Key_Up:
        processInput(1, Direction::Up, event->key());
        break;
    case Qt::Key_Down:
        processInput(1, Direction::Down, event->key());
        break;
    default:
        QWidget::keyPressEvent(event);
    }
}

void Board::keyReleaseEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_A:
    case Qt::Key_D:
    case Qt::Key_W:
    case Qt::Key_S:
        stopBoost(0, event->key());
        break;
    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_Up:
    case Qt::Key_Down:
        stopBoost(1, event->key());
        break;
    default:
        QWidget::keyReleaseEvent(event);
    }
}

void Board::updateGame()
{
    if (!m_inGame || m_paused)
        return;

    const qint64 now = m_runTimer.elapsed();
    if (m_lastUpdateMs == 0)
        m_lastUpdateMs = now;
    const qint64 deltaMs = now - m_lastUpdateMs;
    m_lastUpdateMs = now;

    if (deltaMs > 0)
        updateBoostState(deltaMs);

    accelerate();

    if (deltaMs > 0)
        m_moveAccumulatorMs += deltaMs;

    int steps = 0;
    if (m_currentDelay > 0)
        steps = static_cast<int>(m_moveAccumulatorMs / m_currentDelay);

    if (steps == 0)
        return;

    m_moveAccumulatorMs -= steps * m_currentDelay;

    while (steps-- > 0) {
        std::array<int, 2> moveBudget{};
        for (std::size_t i = 0; i < m_snakes.size(); ++i) {
            const Snake &snake = m_snakes[i];
            if (!snake.alive || snake.segments.isEmpty())
                continue;
            moveBudget[i] = 1;
            if (snake.boosting && snake.boostCharge > 0.0)
                moveBudget[i] += 1;
        }

        while (true) {
            std::array<bool, 2> moving{false, false};
            bool anyMove = false;
            for (std::size_t i = 0; i < moveBudget.size(); ++i) {
                if (moveBudget[i] > 0) {
                    moving[i] = true;
                    --moveBudget[i];
                    anyMove = true;
                }
            }

            if (!anyMove)
                break;

            if (processStep(moving)) {
                m_moveAccumulatorMs = 0;
                return;
            }
        }
    }

    update();
}

void Board::placeFood()
{
    QPoint candidate;
    do {
        candidate = randomGridPoint(m_boardWidth, m_boardHeight, DOT_SIZE);
    } while (occupiesCell(candidate));

    m_food = candidate;
}

void Board::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);

    const QSize newSize = event->size();
    const int alignedWidth = newSize.width() - (newSize.width() % DOT_SIZE);
    const int alignedHeight = newSize.height() - (newSize.height() % DOT_SIZE);

    if (alignedWidth > 0 && alignedHeight > 0) {
        m_boardWidth = alignedWidth;
        m_boardHeight = alignedHeight;
    }
}

void Board::applyCurrentSpeed()
{
    if (!m_paused)
        m_timer.start(FRAME_INTERVAL_MS);
    else
        m_timer.stop();
}

void Board::accelerate()
{
    if (!updateSpeedLevel())
        return;

    const double multiplier = std::pow(m_speedFactor, m_speedLevel);
    const int newDelay =
        std::max(MIN_DELAY_MS, static_cast<int>(std::round(m_baseDelayMs * multiplier)));
    if (newDelay == m_currentDelay)
        return;

    m_currentDelay = newDelay;
    applyCurrentSpeed();
}

void Board::drawHud(QPainter &painter) const
{
    painter.save();

    const int padding = 14;
    QFont font = painter.font();
    font.setPointSize(14);
    font.setBold(true);
    painter.setFont(font);

    const auto formatScoreText = [](const Snake &snake) {
        if (snake.lives <= 0)
            return QStringLiteral("KO");
        return QString::number(snake.score);
    };

    const QString player1Text = QStringLiteral("%1: %2").arg(m_snakes[0].label, formatScoreText(m_snakes[0]));
    const QString player2Text = QStringLiteral("%1: %2").arg(m_snakes[1].label, formatScoreText(m_snakes[1]));
    const double cellsPerSecond = currentCellsPerSecond();
    const QString speedText =
        QStringLiteral("Speed: %1 Felder/s").arg(QString::number(cellsPerSecond, 'f', 1));

    const QFontMetrics metrics(font);
    QFont heartFont = painter.font();
    heartFont.setPointSize(18);
    QFontMetrics heartMetrics(heartFont);

    const int textHeight = metrics.height();
    const int heartsHeight = heartMetrics.height();
    const int barHeight = 14;
    const int hudHeight = padding + textHeight + 6 + heartsHeight + 8 + barHeight + padding;
    QRect hudRect(0, 0, width(), hudHeight);

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 180));
    painter.drawRect(hudRect);

    painter.setPen(Qt::white);
    const int textBaseline = padding + metrics.ascent();
    painter.drawText(padding, textBaseline, player1Text);
    const int speedWidth = metrics.horizontalAdvance(speedText);
    painter.drawText((width() - speedWidth) / 2, textBaseline, speedText);
    const int player2Width = metrics.horizontalAdvance(player2Text);
    painter.drawText(width() - padding - player2Width, textBaseline, player2Text);

    const int heartsBaseline = textBaseline + metrics.descent() + 6 + heartMetrics.ascent();
    const auto drawHearts = [&](const Snake &snake, bool alignLeft) {
        painter.save();
        painter.setFont(heartFont);
        painter.setPen(QColor(220, 70, 90));
        QString hearts(snake.lives, QChar(0x2665));
        if (hearts.isEmpty()) {
            painter.restore();
            return;
        }
        if (alignLeft) {
            painter.drawText(padding, heartsBaseline, hearts);
        } else {
            const int heartsWidth = heartMetrics.horizontalAdvance(hearts);
            painter.drawText(width() - padding - heartsWidth, heartsBaseline, hearts);
        }
        painter.restore();
    };

    drawHearts(m_snakes[0], true);
    drawHearts(m_snakes[1], false);

    const int barWidth = 200;
    const int barY = heartsBaseline + heartMetrics.descent() + 8;

    const auto drawBoostBar = [&](const Snake &snake, int x) {
        QRectF frame(x, barY, barWidth, barHeight);
        painter.setPen(QColor(200, 200, 200, 180));
        painter.setBrush(QColor(20, 20, 20, 200));
        painter.drawRoundedRect(frame, barHeight / 2, barHeight / 2);

        const double clamped = std::clamp(snake.boostCharge, 0.0, 1.0);
        if (clamped > 0.0) {
            const double fillWidth = frame.width() * clamped;
            QColor fill = snake.boosting ? QColor(255, 230, 120)
                                         : (clamped >= 1.0 ? QColor(110, 255, 150)
                                                           : QColor(70, 170, 255));
            painter.setPen(Qt::NoPen);
            painter.setBrush(fill);
            painter.drawRoundedRect(QRectF(frame.left(), frame.top(), fillWidth, frame.height()),
                                    barHeight / 2,
                                    barHeight / 2);
        }

        painter.setPen(Qt::white);
        QFont barFont = painter.font();
        barFont.setPointSize(11);
        painter.setFont(barFont);
        const QString label =
            QStringLiteral("Boost %1%").arg(QString::number(std::lround(clamped * 100)));
        painter.drawText(frame, Qt::AlignCenter, label);
    };

    drawBoostBar(m_snakes[0], padding);
    drawBoostBar(m_snakes[1], width() - padding - barWidth);

    painter.restore();
}

void Board::initSnakes()
{
    const auto alignToGrid = [](int value) {
        return (value / DOT_SIZE) * DOT_SIZE;
    };

    const int startX1 = alignToGrid(m_boardWidth / 4);
    const int startX2 = alignToGrid((3 * m_boardWidth) / 4);
    const int startY1 = std::max(DOT_SIZE, alignToGrid(m_boardHeight / 3));
    const int startY2 = std::min(m_boardHeight - DOT_SIZE, alignToGrid((2 * m_boardHeight) / 3));

    Snake &player1 = m_snakes[0];
    player1.segments.clear();
    for (int i = 0; i < INITIAL_LENGTH; ++i)
        player1.segments.append(QPoint(startX1 - i * DOT_SIZE, startY1));
    player1.direction = Direction::Right;
    player1.alive = true;
    player1.score = 0;
    player1.lives = STARTING_LIVES;
    player1.nextExtraLifeScore = EXTRA_LIFE_SCORE;
    player1.color = QColor(0, 255, 170);
    player1.baseName = m_settings.player1Name;
    player1.label = QStringLiteral("%1 (WASD)").arg(player1.baseName);
    player1.deathReason.clear();
    player1.boostCharge = 0.0;
    player1.boosting = false;
    player1.boostKey = 0;

    Snake &player2 = m_snakes[1];
    player2.segments.clear();
    for (int i = 0; i < INITIAL_LENGTH; ++i)
        player2.segments.append(QPoint(startX2 + i * DOT_SIZE, startY2));
    player2.direction = Direction::Left;
    player2.alive = true;
    player2.score = 0;
    player2.lives = STARTING_LIVES;
    player2.nextExtraLifeScore = EXTRA_LIFE_SCORE;
    player2.color = QColor(80, 180, 255);
    player2.baseName = m_settings.player2Name;
    player2.label = QStringLiteral("%1 (Pfeile)").arg(player2.baseName);
    player2.deathReason.clear();
    player2.boostCharge = 0.0;
    player2.boosting = false;
    player2.boostKey = 0;
}

bool Board::handleDirectionChange(int playerIndex, Direction requested)
{
    if (playerIndex < 0 || playerIndex >= static_cast<int>(m_snakes.size()))
        return false;

    Snake &snake = m_snakes[playerIndex];
    if (!snake.alive)
        return false;

    Direction previous = snake.direction;
    if (isOpposite(snake.direction, requested))
        return false;

    const bool changed = (previous != requested);
    if (changed)
        snake.direction = requested;

    if (changed && snake.boosting) {
        snake.boosting = false;
        snake.boostKey = 0;
    }

    return changed;
}

void Board::pauseGame()
{
    if (m_paused)
        return;
    m_paused = true;
    m_timer.stop();
    m_lastUpdateMs = m_runTimer.elapsed();
}

void Board::resumeGame()
{
    if (!m_paused)
        return;
    m_paused = false;
    m_lastUpdateMs = m_runTimer.elapsed();
    applyCurrentSpeed();
}

void Board::handleBoostRequest(int playerIndex, Direction requested, int key)
{
    if (playerIndex < 0 || playerIndex >= static_cast<int>(m_snakes.size()))
        return;

    Snake &snake = m_snakes[playerIndex];
    if (!snake.alive)
        return;

    if (snake.direction != requested)
        return;

    if (snake.boostCharge <= 0.0)
        return;

    snake.boosting = true;
    snake.boostKey = key;
}

void Board::stopBoost(int playerIndex, int key)
{
    if (playerIndex < 0 || playerIndex >= static_cast<int>(m_snakes.size()))
        return;

    Snake &snake = m_snakes[playerIndex];
    if (snake.boostKey != key)
        return;

    snake.boosting = false;
    snake.boostKey = 0;
}

bool Board::willCollideWithSnake(int playerIndex,
                                 const QPoint &nextHead,
                                 bool grow,
                                 const std::array<bool, 2> &growStates,
                                 QString *reason) const
{
    if (playerIndex < 0 || playerIndex >= static_cast<int>(m_snakes.size()))
        return false;

    const Snake &self = m_snakes[playerIndex];
    int selfLimit = self.segments.size() - (grow ? 0 : 1);
    selfLimit = std::max(0, selfLimit);
    for (int i = 0; i < selfLimit; ++i) {
        if (self.segments[i] == nextHead) {
            if (reason) {
                *reason = QStringLiteral("%1 hat sich selbst gebissen").arg(self.label);
            }
            return true;
        }
    }

    for (std::size_t other = 0; other < m_snakes.size(); ++other) {
        if (other == static_cast<std::size_t>(playerIndex))
            continue;
        const Snake &target = m_snakes[other];
        if (!target.alive)
            continue;

        int otherLimit = target.segments.size() - (growStates[other] ? 0 : 1);
        otherLimit = std::max(0, otherLimit);
        for (int i = 0; i < otherLimit; ++i) {
            if (target.segments[i] == nextHead) {
                if (reason) {
                    *reason = QStringLiteral("%1 ist in %2 gekracht")
                                  .arg(m_snakes[playerIndex].label, target.label);
                }
                return true;
            }
        }
    }

    return false;
}

bool Board::occupiesCell(const QPoint &pos) const
{
    for (const Snake &snake : m_snakes) {
        if (!snake.alive)
            continue;
        for (const QPoint &segment : snake.segments) {
            if (segment == pos)
                return true;
        }
    }
    return false;
}

bool Board::isOpposite(Direction a, Direction b)
{
    return (a == Direction::Left && b == Direction::Right) ||
           (a == Direction::Right && b == Direction::Left) ||
           (a == Direction::Up && b == Direction::Down) ||
           (a == Direction::Down && b == Direction::Up);
}

bool Board::updateSpeedLevel()
{
    if (!m_runTimer.isValid())
        return false;

    const int elapsedMs = static_cast<int>(m_runTimer.elapsed());
    const int newLevel = elapsedMs / m_speedIntervalMs;
    if (newLevel > m_speedLevel) {
        m_speedLevel = newLevel;
        return true;
    }
    return false;
}

void Board::finishRound(int winnerIndex, bool tie)
{
    m_inGame = false;
    m_paused = true;
    m_timer.stop();

    for (Snake &snake : m_snakes) {
        snake.boosting = false;
        snake.boostKey = 0;
    }

    QString summary;
    if (tie) {
        summary = QStringLiteral("Unentschieden!");
    } else if (winnerIndex >= 0 && winnerIndex < static_cast<int>(m_snakes.size())) {
        summary = QStringLiteral("%1 gewinnt!").arg(m_snakes[winnerIndex].label);
    } else {
        summary = QStringLiteral("Runde beendet");
    }

    m_roundSummary = summary;
    m_lastWinner = tie ? -1 : winnerIndex;
    for (const Snake &snake : m_snakes) {
        recordHighScore(snake.baseName, snake.score);
    }
    update();
    emit roundEnded();
}

double Board::currentCellsPerSecond() const
{
    return 1000.0 / std::max(1, m_currentDelay);
}

void Board::recordHighScore(const QString &name, int score)
{
    if (name.trimmed().isEmpty() || score <= 0)
        return;

    struct Entry {
        QString n;
        int s;
    };
    QVector<Entry> entries;

    QSettings settings(QStringLiteral("Grubmühle Entertainment"), QStringLiteral("Weihnachtsgaudi"));
    const int count = settings.beginReadArray(QStringLiteral("highscores"));
    entries.reserve(count + 1);
    for (int i = 0; i < count; ++i) {
        settings.setArrayIndex(i);
        const QString storedName = settings.value(QStringLiteral("name")).toString();
        const int storedScore = settings.value(QStringLiteral("score"), 0).toInt();
        if (!storedName.isEmpty() && storedScore > 0)
            entries.append({storedName, storedScore});
    }
    settings.endArray();

    entries.append({name.trimmed(), score});
    std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) { return a.s > b.s; });

    settings.beginWriteArray(QStringLiteral("highscores"));
    const int limit = std::min(10, entries.size());
    for (int i = 0; i < limit; ++i) {
        settings.setArrayIndex(i);
        settings.setValue(QStringLiteral("name"), entries.at(i).n);
        settings.setValue(QStringLiteral("score"), entries.at(i).s);
    }
    settings.endArray();
}
bool Board::processStep(const std::array<bool, 2> &moving)
{
    std::array<QPoint, 2> nextHeads{};
    std::array<bool, 2> grow{};
    std::array<bool, 2> prepared{false, false};
    std::array<bool, 2> diedThisStep{false, false};
    bool deathOccurred = false;

    for (std::size_t i = 0; i < m_snakes.size(); ++i) {
        Snake &snake = m_snakes[i];
        if (!snake.alive || !moving[i] || snake.segments.isEmpty())
            continue;

        QPoint nextHead = snake.segments.front();
        switch (snake.direction) {
        case Direction::Left:
            nextHead.rx() -= DOT_SIZE;
            break;
        case Direction::Right:
            nextHead.rx() += DOT_SIZE;
            break;
        case Direction::Up:
            nextHead.ry() -= DOT_SIZE;
            break;
        case Direction::Down:
            nextHead.ry() += DOT_SIZE;
            break;
        }

        bool outOfBounds = nextHead.x() < 0 || nextHead.x() >= m_boardWidth || nextHead.y() < 0 ||
                           nextHead.y() >= m_boardHeight;
        if (m_wrapAround) {
            if (nextHead.x() < 0)
                nextHead.rx() = m_boardWidth - DOT_SIZE;
            else if (nextHead.x() >= m_boardWidth)
                nextHead.rx() = 0;

            if (nextHead.y() < 0)
                nextHead.ry() = m_boardHeight - DOT_SIZE;
            else if (nextHead.y() >= m_boardHeight)
                nextHead.ry() = 0;
            outOfBounds = false;
        }

        if (outOfBounds) {
            snake.alive = false;
            snake.segments.clear();
            snake.deathReason = QStringLiteral("%1 ist gegen die Wand gekracht").arg(snake.label);
            snake.boosting = false;
            snake.boostKey = 0;
            deathOccurred = true;
            diedThisStep[i] = true;
            continue;
        }

        nextHeads[i] = nextHead;
        grow[i] = (nextHead == m_food);
        prepared[i] = true;
    }

    if (prepared[0] && prepared[1] && nextHeads[0] == nextHeads[1]) {
        for (std::size_t i = 0; i < m_snakes.size(); ++i) {
            Snake &snake = m_snakes[i];
            snake.alive = false;
            snake.segments.clear();
            snake.deathReason = QStringLiteral("Kopfanprall in der Mitte");
            snake.boosting = false;
            snake.boostKey = 0;
            diedThisStep[i] = true;
        }
        deathOccurred = true;
    } else {
        for (std::size_t i = 0; i < m_snakes.size(); ++i) {
            Snake &snake = m_snakes[i];
            if (!snake.alive || !prepared[i])
                continue;

            QString collisionReason;
            if (willCollideWithSnake(static_cast<int>(i), nextHeads[i], grow[i], grow, &collisionReason)) {
                snake.alive = false;
                snake.segments.clear();
                snake.deathReason = collisionReason;
                snake.boosting = false;
                snake.boostKey = 0;
                deathOccurred = true;
                diedThisStep[i] = true;
            }
        }
    }

    bool ateFood = false;
    for (std::size_t i = 0; i < m_snakes.size(); ++i) {
        Snake &snake = m_snakes[i];
        if (!snake.alive || !prepared[i])
            continue;

        snake.segments.prepend(nextHeads[i]);
        if (grow[i] && !ateFood) {
            ateFood = true;
            snake.score += 10;
            grantExtraLifeIfNeeded(snake);
        }

        if (!grow[i])
            snake.segments.removeLast();
    }

    if (ateFood)
        placeFood();

    if (deathOccurred) {
        QVector<int> respawnIndices;
        bool eliminationOccurred = false;
        for (std::size_t i = 0; i < m_snakes.size(); ++i) {
            if (!diedThisStep[i])
                continue;
            if (handleLifeLoss(static_cast<int>(i))) {
                eliminationOccurred = true;
            } else {
                respawnIndices.append(static_cast<int>(i));
            }
        }

        if (eliminationOccurred) {
            int winnerIndex = -1;
            int bestScore = std::numeric_limits<int>::min();
            bool tie = false;
            for (std::size_t i = 0; i < m_snakes.size(); ++i) {
                const int score = m_snakes[i].score;
                if (winnerIndex == -1 || score > bestScore) {
                    bestScore = score;
                    winnerIndex = static_cast<int>(i);
                    tie = false;
                } else if (score == bestScore) {
                    tie = true;
                }
            }
            if (tie)
                winnerIndex = -1;

            finishRound(winnerIndex, tie);
            return true;
        }

        for (int index : respawnIndices)
            respawnSnake(index);
    }

    return false;
}

void Board::updateBoostState(qint64 deltaMs)
{
    if (deltaMs <= 0)
        return;

    const double delta = static_cast<double>(deltaMs);
    for (Snake &snake : m_snakes) {
        if (!snake.alive) {
            snake.boosting = false;
            snake.boostKey = 0;
            continue;
        }

        double charge = snake.boostCharge;
        charge += delta / m_boostRechargeMs;
        if (snake.boosting)
            charge -= delta / m_boostDrainMs;

        if (charge <= 0.0) {
            charge = 0.0;
            snake.boosting = false;
            snake.boostKey = 0;
        } else if (charge > 1.0) {
            charge = 1.0;
        }
        snake.boostCharge = charge;
    }
}

bool Board::handleLifeLoss(int playerIndex)
{
    if (playerIndex < 0 || playerIndex >= static_cast<int>(m_snakes.size()))
        return false;

    Snake &snake = m_snakes[playerIndex];
    if (snake.lives > 0)
        --snake.lives;

    if (snake.lives <= 0) {
        snake.lives = 0;
        if (snake.deathReason.isEmpty()) {
            snake.deathReason = QStringLiteral("%1 hat keine Leben mehr").arg(snake.label);
        }
        return true;
    }

    return false;
}

void Board::grantExtraLifeIfNeeded(Snake &snake)
{
    if (snake.nextExtraLifeScore <= 0)
        return;

    while (snake.score >= snake.nextExtraLifeScore) {
        ++snake.lives;
        snake.nextExtraLifeScore += EXTRA_LIFE_SCORE;
    }
}

void Board::respawnSnake(int playerIndex)
{
    if (playerIndex < 0 || playerIndex >= static_cast<int>(m_snakes.size()))
        return;

    Snake &snake = m_snakes[playerIndex];
    snake.segments.clear();

    const int maxAttempts = 300;
    for (int attempt = 0; attempt < maxAttempts; ++attempt) {
        QPoint head = randomGridPoint(m_boardWidth, m_boardHeight, DOT_SIZE);
        if (!isInsideBoard(head))
            continue;

        Direction dir = directionTowardsCenter(head);
        const QPoint delta = directionDelta(dir);
        QVector<QPoint> candidate;
        candidate.reserve(INITIAL_LENGTH);
        candidate.append(head);

        QPoint current = head;
        bool valid = true;
        for (int i = 1; i < INITIAL_LENGTH; ++i) {
            current -= delta;
            if (!isInsideBoard(current)) {
                valid = false;
                break;
            }
            candidate.append(current);
        }
        if (!valid)
            continue;

        bool overlaps = false;
        for (const QPoint &segment : candidate) {
            if (occupiesCell(segment)) {
                overlaps = true;
                break;
            }
        }
        if (overlaps)
            continue;

        snake.segments = candidate;
        snake.direction = dir;
        snake.alive = true;
        snake.deathReason.clear();
        snake.boostCharge = 0.0;
        snake.boosting = false;
        snake.boostKey = 0;
        return;
    }

    const auto alignToGrid = [](int value) {
        return (value / DOT_SIZE) * DOT_SIZE;
    };
    const int fallbackY = (playerIndex == 0) ? alignToGrid(m_boardHeight / 3)
                                             : alignToGrid((2 * m_boardHeight) / 3);
    const int fallbackX = (playerIndex == 0) ? alignToGrid(m_boardWidth / 4)
                                             : alignToGrid((3 * m_boardWidth) / 4);
    QPoint head(fallbackX, fallbackY);
    Direction dir = directionTowardsCenter(head);
    const QPoint delta = directionDelta(dir);
    snake.segments.append(head);
    QPoint current = head;
    for (int i = 1; i < INITIAL_LENGTH; ++i) {
        current -= delta;
        snake.segments.append(current);
    }

    snake.direction = dir;
    snake.alive = true;
    snake.deathReason.clear();
    snake.boostCharge = 0.0;
    snake.boosting = false;
    snake.boostKey = 0;
}

Board::Direction Board::directionTowardsCenter(const QPoint &pos) const
{
    const QPoint center(m_boardWidth / 2, m_boardHeight / 2);
    const int dx = center.x() - pos.x();
    const int dy = center.y() - pos.y();

    if (std::abs(dx) >= std::abs(dy)) {
        if (dx >= 0)
            return Direction::Right;
        return Direction::Left;
    }

    if (dy >= 0)
        return Direction::Down;
    return Direction::Up;
}

QPoint Board::directionDelta(Direction dir) const
{
    switch (dir) {
    case Direction::Left:
        return QPoint(-DOT_SIZE, 0);
    case Direction::Right:
        return QPoint(DOT_SIZE, 0);
    case Direction::Up:
        return QPoint(0, -DOT_SIZE);
    case Direction::Down:
        return QPoint(0, DOT_SIZE);
    }
    return QPoint(DOT_SIZE, 0);
}

bool Board::isInsideBoard(const QPoint &pos) const
{
    return pos.x() >= 0 && pos.x() < m_boardWidth && pos.y() >= 0 && pos.y() < m_boardHeight;
}
