#pragma once

#include <QString>

struct GameSettings
{
    bool wrapAround = true;
    double startSpeed = 15.0;                // cells per second
    double boostRechargeSeconds = 30.0;      // seconds to fill boost reserve
    double boostConsumeSeconds = 1.0;        // seconds requested for full drain
    QString player1Name = QStringLiteral("Spieler 1");
    QString player2Name = QStringLiteral("Spieler 2");
    double speedIncreasePercent = 5.0;       // percentage per interval
    double speedIncreaseIntervalSeconds = 5.0;

    static GameSettings load();
    void save() const;
};
