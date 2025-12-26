#include "OptionsOverlay.h"

#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

OptionsOverlay::OptionsOverlay(const GameSettings &settings, QWidget *parent)
    : QWidget(parent)
    , m_settings(settings)
{
    setAttribute(Qt::WA_DeleteOnClose, false);
    setAttribute(Qt::WA_StyledBackground, true);
    setFocusPolicy(Qt::StrongFocus);
    setWindowFlag(Qt::FramelessWindowHint, true);

    buildUi();
    syncFields();
}

void OptionsOverlay::setSettings(const GameSettings &settings)
{
    m_settings = settings;
    syncFields();
}

void OptionsOverlay::buildUi()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(80, 60, 80, 60);
    outer->setSpacing(20);

    QFont bigFont = font();
    bigFont.setPointSize(bigFont.pointSize() * 2);
    setFont(bigFont);

    auto *title = new QLabel(
        QStringLiteral("<h1 style='color:#FBECC6;'>Weihnachtsgaudi</h1>"
                       "<h3 style='color:#f0f0f0;'>Grubmühle Entertainment</h3>"
                       "<p style='color:#dcdcdc;'>Wähle eure Einstellungen. Tab/Shift+Tab wechseln die Felder, "
                       "Enter startet, Esc beendet.</p>"));
    title->setWordWrap(true);
    title->setAlignment(Qt::AlignCenter);
    outer->addWidget(title, 0, Qt::AlignHCenter);

    auto *contentLayout = new QHBoxLayout();
    contentLayout->setSpacing(40);

    m_panel = new QWidget(this);
    m_panel->setObjectName(QStringLiteral("optionsPanel"));
    m_panel->setStyleSheet(QStringLiteral(
        "#optionsPanel {background-color: rgba(0,0,0,0.65); border: 2px solid rgba(255,255,255,0.3); "
        "border-radius: 18px;}"));
    auto *panelLayout = new QVBoxLayout(m_panel);
    panelLayout->setContentsMargins(30, 30, 30, 30);
    panelLayout->setSpacing(18);

    auto *form = new QFormLayout();
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    form->setHorizontalSpacing(20);
    form->setVerticalSpacing(16);

    m_wrapCheck = new QCheckBox(tr("Wrap-Around aktivieren"));
    form->addRow(tr("Spielfeld"), m_wrapCheck);

    m_startSpeedSpin = new QDoubleSpinBox();
    m_startSpeedSpin->setRange(5.0, 60.0);
    m_startSpeedSpin->setSuffix(tr(" Felder/s"));
    m_startSpeedSpin->setDecimals(1);
    form->addRow(tr("Startgeschwindigkeit"), m_startSpeedSpin);

    m_speedPercentSpin = new QDoubleSpinBox();
    m_speedPercentSpin->setRange(0.0, 50.0);
    m_speedPercentSpin->setSuffix(tr(" %"));
    m_speedPercentSpin->setDecimals(1);
    form->addRow(tr("Tempo-Steigerung"), m_speedPercentSpin);

    m_speedIntervalSpin = new QDoubleSpinBox();
    m_speedIntervalSpin->setRange(1.0, 30.0);
    m_speedIntervalSpin->setSuffix(tr(" s"));
    m_speedIntervalSpin->setDecimals(1);
    form->addRow(tr("Intervall"), m_speedIntervalSpin);

    m_boostRechargeSpin = new QDoubleSpinBox();
    m_boostRechargeSpin->setRange(5.0, 90.0);
    m_boostRechargeSpin->setSuffix(tr(" s"));
    m_boostRechargeSpin->setDecimals(1);
    form->addRow(tr("Boost-Aufladung"), m_boostRechargeSpin);

    m_boostConsumeSpin = new QDoubleSpinBox();
    m_boostConsumeSpin->setRange(0.2, 5.0);
    m_boostConsumeSpin->setSuffix(tr(" s"));
    m_boostConsumeSpin->setDecimals(2);
    form->addRow(tr("Boost-Verbrauch"), m_boostConsumeSpin);

    m_player1Edit = new QLineEdit();
    form->addRow(tr("Name Spieler 1"), m_player1Edit);

    m_player2Edit = new QLineEdit();
    form->addRow(tr("Name Spieler 2"), m_player2Edit);

    panelLayout->addLayout(form);

    auto *hint = new QLabel(
        tr("Tipp: Boost mit der aktuellen Richtungstaste aktivieren – die Leiste zeigt eure Reserve."));
    hint->setWordWrap(true);
    hint->setStyleSheet(QStringLiteral("color: #f5f5f5;"));
    panelLayout->addWidget(hint);

    m_startButton = new QPushButton(tr("Weihnachtsgaudi starten"));
    m_startButton->setDefault(true);
    m_startButton->setCursor(Qt::PointingHandCursor);
    QFont btnFont = m_startButton->font();
    btnFont.setPointSize(btnFont.pointSize() * 2);
    m_startButton->setFont(btnFont);
    m_startButton->setStyleSheet(
        QStringLiteral("QPushButton {background: qlineargradient(x1:0,y1:0,x2:1,y2:1, "
                       "stop:0 #f7c66c, stop:1 #f7806c); border: none; color: #202020; "
                       "padding: 14px 24px; font-size: 18px; font-weight: bold; border-radius: 12px;}"
                       "QPushButton:pressed {opacity: 0.85;}"));
    connect(m_startButton, &QPushButton::clicked, this, &OptionsOverlay::handleAccept);
    panelLayout->addWidget(m_startButton, 0, Qt::AlignCenter);

    contentLayout->addWidget(m_panel, 1);

    m_scorePanel = new QWidget(this);
    m_scorePanel->setObjectName(QStringLiteral("scorePanel"));
    m_scorePanel->setStyleSheet(QStringLiteral(
        "#scorePanel {background-color: rgba(255,255,255,0.08); border: 2px solid rgba(255,255,255,0.25); "
        "border-radius: 18px;}"));
    auto *scoreLayout = new QVBoxLayout(m_scorePanel);
    scoreLayout->setContentsMargins(24, 24, 24, 24);
    scoreLayout->setSpacing(12);

    m_scoreTitle =
        new QLabel(QStringLiteral("<h2 style='color:#ffd27f;'>Highscores</h2><p style='color:#e0e0e0;'>"
                                  "Beste Runden der Festtage</p>"));
    m_scoreTitle->setAlignment(Qt::AlignCenter);
    scoreLayout->addWidget(m_scoreTitle);

    m_scoreListLayout = new QVBoxLayout();
    m_scoreListLayout->setSpacing(10);
    scoreLayout->addLayout(m_scoreListLayout);

    contentLayout->addWidget(m_scorePanel, 1);

    outer->addLayout(contentLayout, 1);

    refreshScores();
}

void OptionsOverlay::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    QLinearGradient bg(rect().topLeft(), rect().bottomRight());
    bg.setColorAt(0, QColor(15, 20, 35));
    bg.setColorAt(1, QColor(5, 5, 15));
    painter.fillRect(rect(), bg);

    painter.setPen(QPen(QColor(60, 70, 90, 120), 1));
    const int gridSize = 40;
    for (int x = 0; x < width(); x += gridSize)
        painter.drawLine(x, 0, x, height());
    for (int y = 0; y < height(); y += gridSize)
        painter.drawLine(0, y, width(), y);

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(255, 255, 255, 50));
    for (int i = 0; i < 80; ++i) {
        const int x = (i * 73) % width();
        const int y = (i * 41) % height();
        painter.drawEllipse(QPoint(x, y), 1, 1);
    }
}

void OptionsOverlay::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        hide();
        emit rejected();
        return;
    }
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        handleAccept();
        return;
    }
    QWidget::keyPressEvent(event);
}

void OptionsOverlay::handleAccept()
{
    m_settings.wrapAround = m_wrapCheck->isChecked();
    m_settings.startSpeed = m_startSpeedSpin->value();
    m_settings.speedIncreasePercent = m_speedPercentSpin->value();
    m_settings.speedIncreaseIntervalSeconds = m_speedIntervalSpin->value();
    m_settings.boostRechargeSeconds = m_boostRechargeSpin->value();
    m_settings.boostConsumeSeconds = m_boostConsumeSpin->value();
    auto normalized = [](const QString &text, const QString &fallback) {
        const QString trimmed = text.trimmed();
        return trimmed.isEmpty() ? fallback : trimmed;
    };
    m_settings.player1Name = normalized(m_player1Edit->text(), QStringLiteral("Spieler 1"));
    m_settings.player2Name = normalized(m_player2Edit->text(), QStringLiteral("Spieler 2"));

    hide();
    emit accepted(m_settings);
}

void OptionsOverlay::syncFields()
{
    if (!m_wrapCheck)
        return;

    m_wrapCheck->setChecked(m_settings.wrapAround);
    m_startSpeedSpin->setValue(m_settings.startSpeed);
    m_speedPercentSpin->setValue(m_settings.speedIncreasePercent);
    m_speedIntervalSpin->setValue(m_settings.speedIncreaseIntervalSeconds);
    m_boostRechargeSpin->setValue(m_settings.boostRechargeSeconds);
    m_boostConsumeSpin->setValue(m_settings.boostConsumeSeconds);
    m_player1Edit->setText(m_settings.player1Name);
    m_player2Edit->setText(m_settings.player2Name);

    refreshScores();
}

void OptionsOverlay::refreshScores()
{
    if (!m_scoreListLayout)
        return;

    QLayoutItem *child;
    while ((child = m_scoreListLayout->takeAt(0)) != nullptr) {
        if (child->widget())
            child->widget()->deleteLater();
        delete child;
    }

    QSettings settings(QStringLiteral("Grubmühle Entertainment"),
                       QStringLiteral("Weihnachtsgaudi"));
    const int count = settings.beginReadArray(QStringLiteral("highscores"));

    struct Entry {
        QString name;
        int score;
    };
    QVector<Entry> entries;
    entries.reserve(count);

    for (int i = 0; i < count; ++i) {
        settings.setArrayIndex(i);
        const int score = settings.value(QStringLiteral("score"), 0).toInt();
        const QString name = settings.value(QStringLiteral("name")).toString();
        if (!name.isEmpty())
            entries.append({name, score});
    }
    settings.endArray();

    std::sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) {
        return a.score > b.score;
    });

    if (entries.isEmpty()) {
        auto *label = new QLabel(tr("Noch keine Rekorde – Zeit, Geschichte zu schreiben!"));
        label->setStyleSheet(QStringLiteral("color: #f0f0f0;"));
        label->setAlignment(Qt::AlignCenter);
        m_scoreListLayout->addWidget(label);
        return;
    }

    const int displayCount = std::min(5, entries.size());
    for (int i = 0; i < displayCount; ++i) {
        const Entry &entry = entries.at(i);
        auto *label = new QLabel(
            QStringLiteral("<b style='color:%1;'>%2.</b> <span style='color:#f0f0f0;'>%3</span>"
                           "<span style='color:#ffd27f;'> — %4 Punkte</span>")
                .arg(i == 0 ? QStringLiteral("#a1f28c")
                            : (i == 1 ? QStringLiteral("#b3d3ff") : QStringLiteral("#fdd985")))
                .arg(i + 1)
                .arg(entry.name.toHtmlEscaped())
                .arg(entry.score));
        label->setAlignment(Qt::AlignLeft);
        m_scoreListLayout->addWidget(label);
    }
}
