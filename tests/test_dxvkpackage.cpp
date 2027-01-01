#include "dxvkpackage.h"

#include <QByteArray>
#include <QString>

#include <cstdio>

static int failures = 0;

static void check(bool condition, const char *name)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", name);
        ++failures;
    }
}

static void put16(QByteArray &bytes, int offset, quint16 value)
{
    for (int i = 0; i < 2; ++i)
        bytes[offset + i] = static_cast<char>((value >> (i * 8)) & 0xff);
}

static void put32(QByteArray &bytes, int offset, quint32 value)
{
    for (int i = 0; i < 4; ++i)
        bytes[offset + i] = static_cast<char>((value >> (i * 8)) & 0xff);
}

static void put64(QByteArray &bytes, int offset, quint64 value)
{
    for (int i = 0; i < 8; ++i)
        bytes[offset + i] = static_cast<char>((value >> (i * 8)) & 0xff);
}

static QByteArray makeArm64xPe()
{
    QByteArray pe(0x500, '\0');
    pe[0] = 'M';
    pe[1] = 'Z';
    put32(pe, 0x3c, 0x80);
    put32(pe, 0x80, 0x00004550);
    put16(pe, 0x84, 0xaa64);
    put16(pe, 0x86, 1);
    put16(pe, 0x94, 0xf0);
    put16(pe, 0x98, 0x20b);
    put32(pe, 0x98 + 112 + 10 * 8, 0x2000);

    const int section = 0x98 + 0xf0;
    put32(pe, section + 8, 0x200);
    put32(pe, section + 12, 0x2000);
    put32(pe, section + 20, 0x300);
    put32(pe, 0x300, 0xd0);
    put64(pe, 0x300 + 0xc8, 0x4000);
    return pe;
}

static QByteArray makeI386Pe()
{
    QByteArray pe(0x100, '\0');
    pe[0] = 'M';
    pe[1] = 'Z';
    put32(pe, 0x3c, 0x80);
    put32(pe, 0x80, 0x00004550);
    put16(pe, 0x84, 0x014c);
    put16(pe, 0x94, 0xe0);
    put16(pe, 0x98, 0x010b);
    return pe;
}

int main()
{
    check(DxvkPackage::normalizeArchivePath("./files/lib/wine/dxvk/aarch64-windows/dxgi.dll")
              == "files/lib/wine/dxvk/aarch64-windows/dxgi.dll",
          "normalizes archive paths");
    check(DxvkPackage::normalizeArchivePath("../outside.dll").isEmpty(),
          "rejects parent traversal");
    check(DxvkPackage::normalizeArchivePath("/etc/passwd").isEmpty(),
          "rejects absolute paths");
    check(DxvkPackage::isManagedDllPath("files/lib/wine/dxvk/aarch64-windows/dxgi.dll"),
          "accepts managed ARM64 DXGI");
    check(DxvkPackage::isManagedDllPath("files/lib/wine/dxvk/i386-windows/d3d11.dll"),
          "accepts managed i386 D3D11");
    check(!DxvkPackage::isManagedDllPath("files/lib/wine/dxvk/aarch64-windows/d3d8.dll"),
          "leaves Proton's D3D8 untouched");
    check(!DxvkPackage::isManagedDllPath("files/lib/wine/other/aarch64-windows/dxgi.dll"),
          "rejects non-DXVK paths");

    const QByteArray arm64x = makeArm64xPe();
    check(DxvkPackage::isArm64xPe(arm64x), "recognizes ARM64X PE");
    QByteArray plainArm64 = arm64x;
    put64(plainArm64, 0x300 + 0xc8, 0);
    check(!DxvkPackage::isArm64xPe(plainArm64), "rejects plain ARM64 PE");
    QByteArray wrongMachine = arm64x;
    put16(wrongMachine, 0x84, 0x8664);
    check(!DxvkPackage::isArm64xPe(wrongMachine), "rejects x86-64 PE for ARM64X");
    check(DxvkPackage::isI386Pe(makeI386Pe()), "recognizes i386 PE");
    check(!DxvkPackage::isI386Pe(arm64x), "rejects ARM64 PE for i386 directory");
    check(!DxvkPackage::isArm64xPe(QByteArray("not a PE")), "rejects malformed PE");

    return failures ? 1 : 0;
}
