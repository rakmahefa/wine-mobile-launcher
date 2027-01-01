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

// Les libellés contiennent « × » et « — » : les comparaisons passent par
// QString/QStringLiteral, jamais par QLatin1String qui lirait l'UTF-8 du source
// comme du Latin-1.
static void checkLabel(const QString &actual, const QString &expected, const char *what)
{
    if (actual != expected) {
        std::fprintf(stderr, "FAIL %s : attendu <%s>, obtenu <%s>\n", what,
                     qUtf8Printable(expected), qUtf8Printable(actual));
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

static QString labelOf(const QVariantList &presets, int index)
{
    return presets.at(index).toMap().value(QStringLiteral("label")).toString();
}

int main()
{
    const QString times = QStringLiteral("×");

    // OnePlus 8 : dalle 1080×2400 (20:9), aucune mise à l'échelle Plasma.
    const QVariantList oneplus = resolutionPresets(QSize(1080, 2400), 1080);
    check(heightsOf(oneplus) == QList<int>({0, 1080, 900, 810, 720, 540, 360}),
          "OnePlus 8 : paliers du côté court");
    checkLabel(labelOf(oneplus, 0), QStringLiteral("Aucune limite"),
               "premier palier : aucune limite");
    checkLabel(labelOf(oneplus, 1), QStringLiteral("2400×1080 — dalle complète"),
               "libellé de la dalle complète");
    checkLabel(labelOf(oneplus, 2), QStringLiteral("2000×900 (900p)"),
               "libellé d'un palier intermédiaire");

    // Le ratio de la dalle est conservé par tous les paliers.
    for (const QVariant &entry : oneplus) {
        const QVariantMap map = entry.toMap();
        const int height = map.value(QStringLiteral("height")).toInt();
        if (height == 0)
            continue;
        const QString label = map.value(QStringLiteral("label")).toString();
        const QString resolution = label.section(QLatin1Char(' '), 0, 0);
        const int width = resolution.section(times, 0, 0).toInt();
        const int readHeight = resolution.section(times, 1, 1).toInt();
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
    check(heightsOf(resolutionPresets(QSize(1080, 2400), 540)).count(540) == 1,
          "taille logique dédupliquée");

    // Taille logique hors paliers : ajoutée en fin de liste.
    const QVariantList scaled = resolutionPresets(QSize(1080, 2400), 576);
    check(heightsOf(scaled) == QList<int>({0, 1080, 900, 810, 720, 540, 360, 576}),
          "taille logique ajoutée");
    checkLabel(labelOf(scaled, 7), QStringLiteral("1280×576 (taille logique Plasma)"),
               "libellé de la taille logique");

    // Écran inconnu : seule l'option « aucune limite » reste proposée.
    check(heightsOf(resolutionPresets(QSize())) == QList<int>({0}), "écran inconnu");

    // Écran 16:9 : les paliers suivent son ratio, pas celui d'un téléphone.
    const QVariantList wide = resolutionPresets(QSize(1920, 1080));
    check(heightsOf(wide) == QList<int>({0, 1080, 900, 810, 720, 540, 360}),
          "paliers d'un écran 16:9");
    checkLabel(labelOf(wide, 2), QStringLiteral("1600×900 (900p)"),
               "largeur calculée depuis le ratio de l'écran");

    return failures ? 1 : 0;
}
