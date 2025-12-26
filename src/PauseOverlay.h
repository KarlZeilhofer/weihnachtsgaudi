#pragma once

#include <QWidget>

class QPushButton;

class PauseOverlay : public QWidget
{
    Q_OBJECT

public:
    explicit PauseOverlay(QWidget *parent = nullptr);

signals:
    void resumeRequested();
    void quitToMenuRequested();

protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void buildUi();

    QPushButton *m_quitButton = nullptr;
};
