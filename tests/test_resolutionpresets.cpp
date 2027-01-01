#include "resolutionpresets.h"

#include <cmath>
#include <cstdio>

static int failures = 0;

static void check(bool condition, const char *what)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL %s\n", what);
        ++failures;
    }
}

static QList<int> heightsOf(const QVariantList &presets)
{
    QList<int> heights;
    for (const QVariant &entry : presets)
        heights.append(entry.toMap().value(QStringLiteral("height")).toInt());
    return heights;
}

int main()
{
    // OnePlus 8 : dalle 1080×2400 (20:9), aucune mise à l'échelle Plasma.
    const QVariantList oneplus = resolutionPresets(QSize(1080, 2400), 1080);
    check(heightsOf(oneplus) == QList<int>({0, 1080, 900, 810, 720, 540, 360}),
          "OnePlus 8 : paliers du côté court");
    check(oneplus.first().toMap().value(QStringLiteral("label")).toString()
              == QLatin1String("Aucune limite"),
          "premier palier : aucune limite");
    check(oneplus.at(1).toMap().value(QStringLiteral("label")).toString()
              == QLatin1String("2400×1080 — dalle complète"),
          "libellé de la dalle complète");
    check(oneplus.at(2).toMap().value(QStringLiteral("label")).toString()
              == QLatin1String("2000×900 (900p)"),
          "libellé d'un palier intermédiaire");

    // Le ratio de la dalle est conservé par tous les paliers.
    for (const QVariant &entry : oneplus) {
        const QVariantMap map = entry.toMap();
        const int height = map.value(QStringLiteral("height")).toInt();
        if (height == 0)
            continue;
        const QString label = map.value(QStringLiteral("label")).toString();
        const QString resolution = label.section(QLatin1Char(' '), 0, 0);
        const int width = resolution.section(QLatin1Char('×'), 0, 0).toInt();
        const int readHeight = resolution.section(QLatin1Char('×'), 1, 1).toInt();
        check(readHeight == height, "le libellé annonce le palier");
        check(std::abs(double(width) / height - 2400.0 / 1080.0) < 0.005,
              "ratio 20:9 conservé");
    }

    // Orientation de la dalle indifférente.
    check(heightsOf(resolutionPresets(QSize(2400, 1080), 1080)) == heightsOf(oneplus),
          "portrait et paysage donnent les mêmes paliers");

    // Taille logique Plasma déjà présente dans les paliers : pas de doublon.
    check(heightsOf(resolutionPresets(QSize(1080, 2400), 720))
              == QList<int>({0, 1080, 900, 810, 720, 540, 360}),
          "pas de doublon pour la taille logique");
    const QVariantList scaled = resolutionPresets(QSize(1080, 2400), 540);
    check(heightsOf(scaled).count(540) == 1, "taille logique dédupliquée");

    // Écran inconnu : seule l'option « aucune limite » reste proposée.
    check(heightsOf(resolutionPresets(QSize())) == QList<int>({0}), "écran inconnu");

    // Écran 16:9 : les paliers suivent son ratio, pas celui d'un téléphone.
    const QVariantList wide = resolutionPresets(QSize(1920, 1080));
    check(heightsOf(wide) == QList<int>({0, 1080, 900, 810, 720, 540, 360}),
          "paliers d'un écran 16:9");
    check(wide.at(2).toMap().value(QStringLiteral("label")).toString()
              == QLatin1String("1600×900 (900p)"),
          "largeur calculée depuis le ratio de l'écran");

    return failures ? 1 : 0;
}
