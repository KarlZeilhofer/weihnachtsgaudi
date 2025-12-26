#include "PauseOverlay.h"

#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

PauseOverlay::PauseOverlay(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_DeleteOnClose, false);
    setAttribute(Qt::WA_StyledBackground, true);
    setFocusPolicy(Qt::StrongFocus);
    setWindowFlag(Qt::FramelessWindowHint, true);

    buildUi();
}

void PauseOverlay::buildUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(80, 80, 80, 80);
    layout->setSpacing(30);
    layout->addStretch();

    auto *title =
        new QLabel(QStringLiteral("<h1 style='color:#fbeec6;'>Pause</h1>"
                                  "<p style='color:#e4e4e4;'>Drücke Enter, um weiterzuspielen.</p>"));
    title->setAlignment(Qt::AlignCenter);
    title->setWordWrap(true);
    layout->addWidget(title, 0, Qt::AlignHCenter);

    auto *hint = new QLabel(
        QStringLiteral("<p style='color:#d0d0d0;'>ESC hat das Spiel angehalten. "
                       "Mit Enter geht es weiter, oder beende die Runde über den Button.</p>"));
    hint->setAlignment(Qt::AlignCenter);
    hint->setWordWrap(true);
    layout->addWidget(hint, 0, Qt::AlignHCenter);

    m_quitButton = new QPushButton(QStringLiteral("Beenden & zum Welcome Screen"));
    m_quitButton->setCursor(Qt::PointingHandCursor);
    QFont btnFont = m_quitButton->font();
    btnFont.setPointSize(btnFont.pointSize() * 1.5);
    m_quitButton->setFont(btnFont);
    m_quitButton->setStyleSheet(
        QStringLiteral("QPushButton {background-color: #f27474; color: #1f0f0f; padding: 12px 28px; "
                       "border-radius: 14px; font-weight: bold;} "
                       "QPushButton:pressed {background-color: #db5f5f;}"));
    connect(m_quitButton, &QPushButton::clicked, this, &PauseOverlay::quitToMenuRequested);
    layout->addWidget(m_quitButton, 0, Qt::AlignCenter);

    layout->addStretch();
}

void PauseOverlay::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    painter.fillRect(rect(), QColor(5, 8, 14, 240));

    painter.setPen(QPen(QColor(80, 90, 120, 160), 1));
    const int gridSize = 50;
    for (int x = 0; x < width(); x += gridSize)
        painter.drawLine(x, 0, x, height());
    for (int y = 0; y < height(); y += gridSize)
        painter.drawLine(0, y, width(), y);
}

void PauseOverlay::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter ||
        event->key() == Qt::Key_Space) {
        emit resumeRequested();
        return;
    }

    QWidget::keyPressEvent(event);
}
