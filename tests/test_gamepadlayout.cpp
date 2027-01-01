#include "gamepadlayout.h"

#include <cstdio>

static int failures = 0;

static void check(bool condition, const char *what)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL %s\n", what);
        ++failures;
    }
}

static void checkFile(const QString &actual, const QString &expected, const char *what)
{
    if (actual != expected) {
        std::fprintf(stderr, "FAIL %s : attendu <%s>, obtenu <%s>\n", what,
                     qUtf8Printable(expected), qUtf8Printable(actual));
        ++failures;
    }
}

int main()
{
    const QString config = QStringLiteral("/home/jeu/.config");

    // Profil vide : la disposition commune, à la racine du dossier de configuration.
    checkFile(gamepadLayoutFile(config, QString()),
              QStringLiteral("/home/jeu/.config/wine-mobile-launcher/gamepad-layout.json"),
              "profil commun");
    checkFile(gamepadLayoutFile(config, QStringLiteral("   ")),
              QStringLiteral("/home/jeu/.config/wine-mobile-launcher/gamepad-layout.json"),
              "profil sans identifiant utilisable");

    // Profil de jeu : un fichier par identifiant, dans un sous-dossier.
    checkFile(gamepadLayoutFile(config, QStringLiteral("2f1c6b0e-8a4d-4f7b-9c1e-3a5d7e9f1b2c")),
              QStringLiteral("/home/jeu/.config/wine-mobile-launcher/gamepad-layouts/"
                             "2f1c6b0e-8a4d-4f7b-9c1e-3a5d7e9f1b2c.json"),
              "profil de jeu");

    // Identifiants filtrés : pas de séparateur, pas de remontée de dossier.
    check(gamepadLayoutProfileId(QStringLiteral("../../etc/passwd"))
              == QLatin1String("etcpasswd"),
          "chemin filtré");
    checkFile(gamepadLayoutFile(config, QStringLiteral("../../etc/passwd")),
              QStringLiteral("/home/jeu/.config/wine-mobile-launcher/gamepad-layouts/etcpasswd.json"),
              "chemin filtré vers un simple nom");
    check(gamepadLayoutProfileId(QStringLiteral("jeu 1 (copie)")).isEmpty() == false,
          "identifiant avec espaces conservé en partie");
    check(gamepadLayoutProfileId(QStringLiteral("..")).isEmpty(), "« .. » rejeté");
    check(gamepadLayoutProfileId(QStringLiteral(".")).isEmpty(), "« . » rejeté");

    // Un identifiant très long est tronqué pour rester un nom de fichier valable.
    check(gamepadLayoutProfileId(QString(200, QLatin1Char('a'))).size() == 64,
          "identifiant tronqué à 64 caractères");

    // Deux jeux différents ne partagent pas le même fichier.
    check(gamepadLayoutFile(config, QStringLiteral("jeu-a"))
              != gamepadLayoutFile(config, QStringLiteral("jeu-b")),
          "fichiers distincts par jeu");

    return failures ? 1 : 0;
}
