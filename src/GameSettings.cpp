#include "GameSettings.h"

#include <QSettings>

namespace {
constexpr auto kOrgName = "Grubmühle Entertainment";
constexpr auto kAppName = "Weihnachtsgaudi";
}

GameSettings GameSettings::load()
{
    QSettings settings(QString::fromLatin1(kOrgName), QString::fromLatin1(kAppName));

    GameSettings gs;
    gs.wrapAround = settings.value(QStringLiteral("wrapAround"), gs.wrapAround).toBool();
    gs.startSpeed = settings.value(QStringLiteral("startSpeed"), gs.startSpeed).toDouble();
    gs.boostRechargeSeconds =
        settings.value(QStringLiteral("boostRechargeSeconds"), gs.boostRechargeSeconds).toDouble();
    gs.boostConsumeSeconds =
        settings.value(QStringLiteral("boostConsumeSeconds"), gs.boostConsumeSeconds).toDouble();
    gs.player1Name = settings.value(QStringLiteral("player1Name"), gs.player1Name).toString();
    gs.player2Name = settings.value(QStringLiteral("player2Name"), gs.player2Name).toString();
    gs.speedIncreasePercent =
        settings.value(QStringLiteral("speedIncreasePercent"), gs.speedIncreasePercent).toDouble();
    gs.speedIncreaseIntervalSeconds =
        settings
            .value(QStringLiteral("speedIncreaseIntervalSeconds"), gs.speedIncreaseIntervalSeconds)
            .toDouble();

    return gs;
}

void GameSettings::save() const
{
    QSettings settings(QString::fromLatin1(kOrgName), QString::fromLatin1(kAppName));

    settings.setValue(QStringLiteral("wrapAround"), wrapAround);
    settings.setValue(QStringLiteral("startSpeed"), startSpeed);
    settings.setValue(QStringLiteral("boostRechargeSeconds"), boostRechargeSeconds);
    settings.setValue(QStringLiteral("boostConsumeSeconds"), boostConsumeSeconds);
    settings.setValue(QStringLiteral("player1Name"), player1Name);
    settings.setValue(QStringLiteral("player2Name"), player2Name);
    settings.setValue(QStringLiteral("speedIncreasePercent"), speedIncreasePercent);
    settings.setValue(QStringLiteral("speedIncreaseIntervalSeconds"), speedIncreaseIntervalSeconds);
}
