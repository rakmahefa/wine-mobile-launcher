#pragma once

#include <QList>
#include <QSize>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

#include <cmath>

// Paliers de « résolution maximale vue par le jeu » : chaque palier est une
// fraction du côté court de la dalle, avec les proportions de la dalle (un
// écran 1080×2400 donne 2400×1080, 2000×900, 1800×810, 1600×720, 1200×540 et
// 800×360). La valeur transmise à Wine (WINE_WAYLAND_MAX_HEIGHT) reste le côté
// court ; le pilote Wayland patché applique le ratio de l'écran.
//
// Entrées renvoyées : { label, height } où height == 0 signifie « aucune limite ».
inline QVariantList resolutionPresets(const QSize &physicalScreen, int logicalShortSide = 0)
{
    QVariantList presets;
    presets.append(QVariantMap{{QStringLiteral("label"), QStringLiteral("Aucune limite")},
                               {QStringLiteral("height"), 0}});

    const int shortSide = qMin(physicalScreen.width(), physicalScreen.height());
    const int longSide = qMax(physicalScreen.width(), physicalScreen.height());
    if (shortSide <= 0 || longSide <= 0)
        return presets;

    const auto label = [&](int height) {
        const int width = qRound(double(height) * longSide / shortSide);
        return QStringLiteral("%1×%2").arg(width).arg(height);
    };

    // Du plus grand au plus petit, ratio de la dalle conservé.
    const struct Step {
        int numerator;
        int denominator;
    } steps[] = {{1, 1}, {5, 6}, {3, 4}, {2, 3}, {1, 2}, {1, 3}};
    QList<int> heights;
    for (const Step &step : steps) {
        const int height = qRound(double(shortSide) * step.numerator / step.denominator);
        if (height <= 0 || heights.contains(height))
            continue;
        heights.append(height);
        presets.append(QVariantMap{
            {QStringLiteral("label"),
             height == shortSide ? label(height) + QStringLiteral(" — dalle complète")
                                 : label(height) + QStringLiteral(" (%1p)").arg(height)},
            {QStringLiteral("height"), height}});
    }

    // Taille logique de Plasma (échelle fractionnaire) : utile aux jeux qui
    // prennent la résolution logique annoncée par le compositeur.
    if (logicalShortSide > 0 && !heights.contains(logicalShortSide)) {
        presets.append(QVariantMap{
            {QStringLiteral("label"),
             label(logicalShortSide) + QStringLiteral(" (taille logique Plasma)")},
            {QStringLiteral("height"), logicalShortSide}});
    }
    return presets;
}
