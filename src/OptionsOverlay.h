#pragma once

#include "GameSettings.h"

#include <QWidget>

class QLabel;
class QVBoxLayout;

class QCheckBox;
class QDoubleSpinBox;
class QLineEdit;
class QPushButton;

class OptionsOverlay : public QWidget
{
    Q_OBJECT

public:
    explicit OptionsOverlay(const GameSettings &settings, QWidget *parent = nullptr);
    void setSettings(const GameSettings &settings);

signals:
    void accepted(const GameSettings &settings);
    void rejected();

protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    void handleAccept();
    void syncFields();

private:
    void buildUi();
    void refreshScores();

    GameSettings m_settings;
    QCheckBox *m_wrapCheck = nullptr;
    QDoubleSpinBox *m_startSpeedSpin = nullptr;
    QDoubleSpinBox *m_speedPercentSpin = nullptr;
    QDoubleSpinBox *m_speedIntervalSpin = nullptr;
    QDoubleSpinBox *m_boostRechargeSpin = nullptr;
    QDoubleSpinBox *m_boostConsumeSpin = nullptr;
    QLineEdit *m_player1Edit = nullptr;
    QLineEdit *m_player2Edit = nullptr;
    QPushButton *m_startButton = nullptr;
    QWidget *m_panel = nullptr;
    QWidget *m_scorePanel = nullptr;
    QLabel *m_scoreTitle = nullptr;
    QVBoxLayout *m_scoreListLayout = nullptr;
};
