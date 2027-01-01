#pragma once

#include <QString>

// Profils de disposition de la manette à l'écran : un fichier JSON par profil.
// - profil vide (disposition commune à tous les jeux) :
//   <config>/wine-mobile-launcher/gamepad-layout.json
// - profil d'un jeu :
//   <config>/wine-mobile-launcher/gamepad-layouts/<id>.json
// L'identifiant vient de l'UUID du jeu ; il est filtré pour ne garder qu'un nom
// de fichier simple (pas de séparateur, pas de « .. » qui sortirait du dossier).
inline QString gamepadLayoutProfileId(const QString &raw)
{
    QString id;
    for (const QChar c : raw) {
        const ushort u = c.unicode();
        const bool allowed = (u >= '0' && u <= '9') || (u >= 'a' && u <= 'z')
                          || (u >= 'A' && u <= 'Z') || u == '-' || u == '_' || u == '.';
        if (!allowed)
            continue;
        id.append(c);
        if (id.size() >= 64)
            break;
    }
    // Un nom de fichier ne peut pas commencer par « . » (fichiers cachés, « .. »)
    while (id.startsWith(QLatin1Char('.')))
        id.remove(0, 1);
    return id;
}

inline QString gamepadLayoutFile(const QString &configDir, const QString &profileId)
{
    const QString base = configDir + QStringLiteral("/wine-mobile-launcher");
    const QString id = gamepadLayoutProfileId(profileId);
    if (id.isEmpty())
        return base + QStringLiteral("/gamepad-layout.json");
    return base + QStringLiteral("/gamepad-layouts/") + id + QStringLiteral(".json");
}
