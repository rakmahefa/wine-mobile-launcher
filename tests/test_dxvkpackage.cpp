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

static void putSection(QByteArray &pe, int offset, const char *name,
                        quint32 virtualSize, quint32 virtualAddress,
                        quint32 rawSize, quint32 rawOffset)
{
    const QByteArray sectionName(name);
    for (int i = 0; i < 8; ++i)
        pe[offset + i] = i < sectionName.size() ? sectionName.at(i) : '\0';
    put32(pe, offset + 8, virtualSize);
    put32(pe, offset + 12, virtualAddress);
    put32(pe, offset + 16, rawSize);
    put32(pe, offset + 20, rawOffset);
}

static QByteArray makeArm64EcPe()
{
    QByteArray pe(0x800, '\0');
    pe[0] = 'M';
    pe[1] = 'Z';
    put32(pe, 0x3c, 0x80);
    put32(pe, 0x80, 0x00004550);
    put16(pe, 0x84, 0x8664); // ARM64EC COFF Machine is AMD64.
    put16(pe, 0x86, 3);
    put16(pe, 0x94, 0xf0);
    put16(pe, 0x98, 0x20b);
    put32(pe, 0x98 + 112 + 10 * 8, 0x2000);

    const int sections = 0x98 + 0xf0;
    putSection(pe, sections, ".rdata", 0x200, 0x2000, 0x200, 0x400);
    putSection(pe, sections + 40, ".hexpthk", 0x100, 0x3000, 0x100, 0x600);
    putSection(pe, sections + 80, ".a64xrm", 0x100, 0x4000, 0x100, 0x700);
    put32(pe, 0x400, 0xd0);
    put64(pe, 0x400 + 0xc8, 0x12345678);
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
    const QStringList managedDlls = DxvkPackage::dllNames();
    check(managedDlls.size() == 4, "manages exactly the four DLLs shipped and intended for replacement");
    check(managedDlls.contains("d3d9.dll"), "includes D3D9");
    check(managedDlls.contains("d3d10core.dll"), "includes D3D10 core");
    check(managedDlls.contains("d3d11.dll"), "includes D3D11");
    check(managedDlls.contains("dxgi.dll"), "includes DXGI");
    check(!managedDlls.contains("d3d10.dll") && !managedDlls.contains("d3d10_1.dll"),
          "does not require DLLs absent from the upstream bundle");
    check(!DxvkPackage::isManagedDllPath("files/lib/wine/dxvk/aarch64-windows/d3d10.dll"),
          "rejects D3D10 forwarding DLL not shipped in this bundle");
    check(!DxvkPackage::isManagedDllPath("files/lib/wine/dxvk/aarch64-windows/d3d10_1.dll"),
          "rejects D3D10_1 forwarding DLL not shipped in this bundle");
    check(!DxvkPackage::isManagedDllPath("files/lib/wine/dxvk/aarch64-windows/d3d8.dll"),
          "leaves Proton's D3D8 untouched");
    check(!DxvkPackage::isManagedDllPath("files/lib/wine/other/aarch64-windows/dxgi.dll"),
          "rejects non-DXVK paths");

    const QByteArray arm64ec = makeArm64EcPe();
    check(DxvkPackage::isArm64EcPe(arm64ec), "recognizes ARM64EC PE");
    QByteArray missingChpe = arm64ec;
    put64(missingChpe, 0x400 + 0xc8, 0);
    check(!DxvkPackage::isArm64EcPe(missingChpe), "rejects PE without CHPE metadata");
    QByteArray nativeArm64 = arm64ec;
    put16(nativeArm64, 0x84, 0xaa64);
    check(!DxvkPackage::isArm64EcPe(nativeArm64), "rejects native ARM64 PE");
    QByteArray missingThunkSection = arm64ec;
    missingThunkSection[0x98 + 0xf0 + 40] = 'x';
    check(!DxvkPackage::isArm64EcPe(missingThunkSection), "rejects PE without ARM64EC thunk section");
    QByteArray missingRangeMap = arm64ec;
    missingRangeMap[0x98 + 0xf0 + 80] = 'x';
    check(!DxvkPackage::isArm64EcPe(missingRangeMap), "rejects PE without ARM64X range map");
    check(DxvkPackage::isI386Pe(makeI386Pe()), "recognizes i386 PE");
    check(!DxvkPackage::isI386Pe(arm64ec), "rejects ARM64EC PE for i386 directory");
    check(!DxvkPackage::isArm64EcPe(QByteArray("not a PE")), "rejects malformed PE");

    return failures ? 1 : 0;
}
