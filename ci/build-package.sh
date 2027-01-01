#!/bin/bash
# Exécuté en root dans un conteneur Arch (x86_64) ou Arch Linux ARM (aarch64).
# /work : dépôt (lecture seule) ; /out : paquets produits.
# Construit le paquet, l'installe, le teste, puis vérifie sa désinstallation.
set -euxo pipefail

# Conteneur : pas de test d'espace disque ni de sandbox, pas de noyau.
sed -i 's/^CheckSpace/#CheckSpace/' /etc/pacman.conf
sed -i '/^\[options\]/a DisableSandbox\nIgnorePkg = linux-aarch64 linux-aarch64-headers' /etc/pacman.conf

pacman-key --init
if [[ $(uname -m) == aarch64 ]]; then
    pacman-key --populate archlinuxarm
else
    pacman-key --populate archlinux
fi
pacman -Syu --noconfirm --needed base-devel sudo namcap

useradd -m builduser
echo 'builduser ALL=(ALL) NOPASSWD: ALL' > /etc/sudoers.d/builduser
cp -r /work /home/builduser/src
chown -R builduser:builduser /home/builduser/src
cd /home/builduser/src/packaging/arch

# makepkg refuse root ; -s installe les dépendances, check() lance les tests.
as_builder=(sudo -Hu builduser env "WML_PKGVER=${WML_PKGVER:-}" "WML_PKGREL=${WML_PKGREL:-}")
"${as_builder[@]}" makepkg -sf --noconfirm
"${as_builder[@]}" makepkg --printsrcinfo > /out/.SRCINFO
namcap PKGBUILD ./*.pkg.tar.* | tee /out/namcap.txt

# --- Installation -------------------------------------------------------------
pkg=$(find . -maxdepth 1 -name 'wine-mobile-launcher-[0-9]*.pkg.tar.*' | head -n1)
pacman -U --noconfirm "$pkg"
if ldd /usr/bin/wine-mobile-launcher | grep 'not found'; then exit 1; fi
export QT_QPA_PLATFORM=offscreen HOME=/tmp/smoke
mkdir -p "$HOME"
timeout 60 wine-mobile-launcher --smoke-test
# L'overlay reste ouvert jusqu'au SIGTERM, puis doit sortir proprement (code 0).
timeout --preserve-status 10 wine-mobile-launcher --gamepad-overlay 90 --standalone

# --- Désinstallation ----------------------------------------------------------
pacman -Qlq wine-mobile-launcher | grep -v '/$' > /tmp/files
pacman -R --noconfirm wine-mobile-launcher | tee /tmp/remove.log
grep -q 'Vos données sont conservées' /tmp/remove.log
while read -r file; do
    if [[ -e $file ]]; then
        echo "Resté après désinstallation : $file"
        exit 1
    fi
done < /tmp/files

cp "$pkg" /out/
(cd /out && sha256sum ./*.pkg.tar.* > "SHA256SUMS-$(uname -m)")
