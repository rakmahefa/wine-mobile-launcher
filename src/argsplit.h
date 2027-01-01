#pragma once

#include <QString>
#include <QStringList>

// Découpe une ligne d'arguments en respectant les guillemets simples/doubles.
// L'antislash n'échappe qu'un guillemet ou un espace : ailleurs il est conservé
// tel quel, pour ne pas détruire les chemins Windows (C:\Jeux, \\serveur\partage).
inline QStringList splitArguments(const QString &line)
{
    QStringList out;
    QString current;
    bool inSingle = false;
    bool inDouble = false;
    bool hasToken = false;
    for (qsizetype i = 0; i < line.size(); ++i) {
        const QChar ch = line.at(i);
        if (ch == QLatin1Char('\\') && !inSingle && i + 1 < line.size()) {
            const QChar next = line.at(i + 1);
            if (next == QLatin1Char('"') || next == QLatin1Char('\'')
                || (!inDouble && next.isSpace())) {
                current += next;
                hasToken = true;
                ++i;
                continue;
            }
        }
        if (ch == QLatin1Char('\'') && !inDouble) {
            inSingle = !inSingle;
            hasToken = true;
            continue;
        }
        if (ch == QLatin1Char('"') && !inSingle) {
            inDouble = !inDouble;
            hasToken = true;
            continue;
        }
        if (ch.isSpace() && !inSingle && !inDouble) {
            if (hasToken) {
                out << current;
                current.clear();
                hasToken = false;
            }
            continue;
        }
        current += ch;
        hasToken = true;
    }
    if (hasToken)
        out << current;
    return out;
}
