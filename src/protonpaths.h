#pragma once

#include <QDir>
#include <QFileInfo>
#include <QString>
#include <QStringList>

// Return the Proton host-binary directory matching the current host ABI.
// GE-Proton's ARM64 mode takes precedence on AArch64; otherwise prefer the
// standard layout and retain support for older Proton releases using dist/bin.
inline QString protonBinDirFor(const QString &root, bool preferArm64)
{
    const QDir protonRoot(root);
    if (preferArm64) {
        const QString arm64 = protonRoot.filePath(QStringLiteral("files/bin-arm64"));
        if (QFileInfo(arm64).isDir())
            return arm64;
    }

    const QStringList candidates{
        QStringLiteral("files/bin"),
        QStringLiteral("dist/bin")
    };
    for (const QString &relative : candidates) {
        const QString dir = protonRoot.filePath(relative);
        if (QFileInfo(dir).isDir())
            return dir;
    }
    return {};
}
