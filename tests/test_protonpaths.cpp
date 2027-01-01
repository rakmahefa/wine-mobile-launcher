#include "protonpaths.h"

#include <QDir>
#include <QTemporaryDir>

#include <cstdio>

static int failures = 0;

static void check(const char *name, const QString &got, const QString &expected)
{
    if (got != expected) {
        std::fprintf(stderr, "FAIL %s: got [%s], expected [%s]\n",
                     name, qPrintable(got), qPrintable(expected));
        ++failures;
    }
}

static bool makeDir(const QString &path)
{
    if (QDir().mkpath(path))
        return true;
    std::fprintf(stderr, "FAIL cannot create test directory [%s]\n", qPrintable(path));
    ++failures;
    return false;
}

int main()
{
    QTemporaryDir temporary;
    if (!temporary.isValid()) {
        std::fprintf(stderr, "FAIL cannot create temporary test directory\n");
        return 1;
    }

    const QString root = temporary.path();
    const QString arm64 = QDir(root).filePath(QStringLiteral("files/bin-arm64"));
    const QString standard = QDir(root).filePath(QStringLiteral("files/bin"));
    const QString legacy = QDir(root).filePath(QStringLiteral("dist/bin"));

    makeDir(arm64);
    makeDir(standard);
    makeDir(legacy);

    // Native AArch64 must follow Proton's default ARM64 host-binary selection.
    check("prefer ARM64", protonBinDirFor(root, true), arm64);

    // x86_64 (or PROTON_USE_ARM64=0) must continue using files/bin.
    check("standard layout", protonBinDirFor(root, false), standard);

    QDir(root).rmdir(QStringLiteral("files/bin-arm64"));
    check("ARM64 requested but unavailable", protonBinDirFor(root, true), standard);

    QDir(root).rmdir(QStringLiteral("files/bin"));
    check("legacy layout", protonBinDirFor(root, false), legacy);

    QDir(root).rmdir(QStringLiteral("dist/bin"));
    check("missing layout", protonBinDirFor(root, true), QString());

    return failures ? 1 : 0;
}
