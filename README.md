# Wine Mobile Launcher

![Build](https://github.com/rakhenmanoa/wine-mobile-launcher/actions/workflows/build.yml/badge.svg)

Un lanceur d'applications Windows (Wine) léger, dans l'esprit de **Lutris**, conçu pour **Plasma Mobile** et les écrans tactiles. Interface **Qt 6 / QML / Kirigami**.

## Fonctionnalités

- **Bibliothèque de jeux** : liste de vos applications Windows (.exe, .msi, .bat, .lnk), avec icône extraite automatiquement de l'exécutable (via `icoutils`, la plus grande variante du .ico jusqu'à 256×256, cache PNG par jeu ; ré-extraction possible depuis la fiche du jeu) ou image choisie manuellement, exécutable et préfixe
- **Affichage** : liste détaillée, grille d'icônes moyennes ou grandes icônes (préférence mémorisée) ; dans les grilles, appui sur une icône = lancement du jeu, appui long = fiche du jeu, sous-icône crayon sur chaque tuile = modifier le jeu
- **Préfixes Wine isolés** : un « C: » virtuel par jeu (comme Lutris) ; création en un clic via `wineboot -i`, ou préfixe automatique nommé d'après le jeu
- **Lancement / arrêt** : la mise en veille et l'extinction de l'écran sont suspendues tant qu'un jeu tourne (inhibition D-Bus KDE) ; lance le jeu avec `WINEPREFIX` correctement défini ; bouton Arrêter (envoie `wineserver -k` au préfixe du jeu) ; option par jeu « Démarrer en plein écran (paysage) » — le jeu tourne dans un `sway` imbriqué dont la sortie est pivotée de 90° (seul le jeu est pivoté, pas l'écran du système ; sens réglable avec `WML_ROTATION=right|left|inverted`), le jeu démarre en fenêtré, puis la fenêtre de sway est passée en vrai plein écran (sans barre de navigation) par un petit script KWin chargé en D-Bus avec `qdbus6` (paquet `qt6-tools`), sans règle de fenêtre persistante ; sans `sway`, bureau virtuel Wine en plein écran sans rotation d'image.
- **Plein écran sans sway (Wayland)** : avec le pilote Wayland de Wine (option par jeu), l'image est pivotée par Wine lui-même, garde ses proportions quand le jeu change de résolution, avec tactile (et option « tactile émulé en souris »), plafond de résolution d'écran et agrandissement FSR 1 — voir « Affichage et graphisme » plus bas
- **Manette à l'écran** : manette tactile virtuelle (uinput) à disposition personnalisable, bouton ⌂ vers l'accueil de Plasma
- **Réglages enregistrés automatiquement** (fiche du jeu et paramètres)
- **Runner configurable** : Wine système (`wine`), binaire personnalisé (Wine-GE…) ou **GE-Proton / Proton** (y compris les builds **aarch64**), avec détection automatique
- **Gestion DXVK ARM64** : sélection du DXVK fourni par GE-Proton ou installation réversible d'une build ARM64X adaptée aux GPU Adreno 6xx ; téléchargement vérifié par SHA-256, sauvegarde des DLL originales et restauration
- **Journal intégré** : sortie stdout/stderr de Wine consultable depuis la page du jeu
- **Journal verbose** : si l'option est cochée, le journal est aussi recopié dans le terminal et enregistré dans `~/.local/share/wine-mobile-launcher/wine-mobile-launcher.log` (rotation à 5 Mo)
- **Persistance** : bibliothèque en JSON dans `~/.local/share/wine-mobile-launcher/` (chemin AppData standard)

## Dépendances

**Runtime** : `wine` (paquet de votre distribution), Qt 6.8+, Kirigami (modules QML KDE), `icoutils` (extraction des icônes des exécutables), `zstd` (lecture des paquets de composants DXVK).

**Compilation** (Debian / Ubuntu / KDE Neon) :

```bash
sudo apt install build-essential cmake \
    qt6-base-dev qt6-declarative-dev \
    kirigami qml6-module-org-kde-kirigami \
    qml6-module-qtquick-controls qml6-module-qtquick-layouts \
    qml6-module-qtquick-dialogs qml6-module-qtquick-templates \
    qml6-module-qtqml-workerscript qqc2-desktop-style
```

*(Les noms de paquets peuvent varier selon la distribution ; sous Arch : `qt6-base`, `qt6-declarative`, `kirigami`, `qqc2-desktop-style`.)*

## Compiler et installer

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build

# Exécution directe depuis le dossier de build :
./build/wine-mobile-launcher

# Ou installation système :
sudo cmake --install build
```

## Packaging Arch Linux / Arch Linux ARM

Un [PKGBUILD](packaging/arch/PKGBUILD) est fourni, ciblé `aarch64` (ALARM) et `x86_64`. Les dépendances listées existent dans le dépôt `extra` d'ALARM pour aarch64 : `qt6-base`, `qt6-declarative`, `kirigami`, `qqc2-desktop-style`, `breeze-icons`.

**Sur un appareil ALARM / Arch** :

```bash
cd packaging/arch
makepkg -f
sudo pacman -U wine-mobile-launcher-*.pkg.tar.zst
```

**En CI (GitHub Actions)** : [build.yml](.github/workflows/build.yml) tourne sur les push vers `main`, les pull requests et à la demande. Il produit un paquet `x86_64` et un paquet `aarch64` (artefacts `pkg-x86_64` / `pkg-aarch64` de la page du run), après les avoir testés, installés puis désinstallés. Un tag `vX.Y.Z` publie une GitHub Release.

## Désinstallation

```bash
wine-mobile-launcher-cleanup            # avant : réglages KWin et fichiers temporaires
wine-mobile-launcher-cleanup --purge    # optionnel : bibliothèque et préfixes par défaut
sudo pacman -Rns wine-mobile-launcher
```

`pacman -R` arrête le lanceur, démonte les partages `/mnt/rp_localN` inutilisés et ne supprime jamais vos données.

## GE-Proton (aarch64)

Dans **Paramètres → Dossier GE-Proton par défaut** (ou, par jeu, dans le champ **GE-Proton** de la fiche d'édition), indiquez le **dossier GE-Proton extrait** (celui qui contient le script `proton` et `files/`). Ordre de priorité : GE-Proton du jeu, Wine du jeu, GE-Proton par défaut, Wine par défaut, `wine` système. Le launcher détecte alors Proton et :

- lance le jeu avec `python3 <dossier>/proton run jeu.exe` (`STEAM_COMPAT_DATA_PATH` = préfixe du jeu, `STEAM_COMPAT_CLIENT_INSTALL_PATH` défini, `PROTONFIXES_DISABLE=1`) ;
- utilise le sous-dossier `pfx/` du préfixe du jeu comme `WINEPREFIX` réel ; « Créer le préfixe » passe aussi par `proton run wineboot` ;
- arrête le jeu avec le `wineserver -k` du dossier GE-Proton ;
- avertit dans le journal si le runner est un binaire x86_64 sur un hôte aarch64 (il faut alors box64/FEX, ou une build GE-Proton aarch64).

`python3` doit être installé. Aucun runtime Steam / pressure-vessel n'est utilisé.

### Gestionnaire DXVK Adreno 6xx

Dans la fiche du jeu, le sélecteur « Moteur Direct3D » permet de conserver les DLL DXVK d'origine de GE-Proton ou de gérer une build ARM64X conçue pour Adreno 6xx. Le paquet est téléchargé depuis les releases DroidDeck Components, vérifié par taille et SHA-256, puis contrôlé avant installation (PE ARM64X dans `aarch64-windows`, PE i386 dans `i386-windows`). Seules les DLL DXVK listées sont remplacées ; `d3d8.dll` et les autres composants restent intacts.

Avant tout remplacement, les fichiers et liens symboliques d'origine sont sauvegardés dans les données de l'application, hors du runner. Le bouton de restauration remet ces fichiers à l'identique. L'application refuse de modifier un runner utilisé par un jeu détecté dans ses processus. Fermez également tout jeu lancé par un autre launcher avant de gérer ses DLL.

La première version proposée est le paquet ARM64EC `dxvk-gplasync-arm64ec-3.2.1-a6xx-1` publié par [DroidDeck Components](https://github.com/The412Banner/DroidDeck), dont le [correctif DXVK rend facultatifs les accès storage buffer 8/16 bits](https://github.com/The412Banner/DroidDeck/blob/main/tools/dxvk/patches/0018-dxvk-make-8-and-16-bit-storage-buffer-access-optional.patch). Ce n'est pas le DXVK générique 2.7.1. Le nom, la taille et le SHA-256 de l'archive sont épinglés dans le code ; une modification du paquet distant est donc rejetée. Sa compatibilité reste à valider jeu par jeu sur le matériel cible. Le gestionnaire ne modifie ni Mesa/Turnip, ni le noyau, ni les préfixes Wine.

## Utilisation

1. **Ajouter un jeu** : bouton « Ajouter un jeu » → nom, exécutable `.exe` (sélecteur de fichiers), préfixe Wine (laisser vide pour un préfixe automatique)
2. **Créer le préfixe** (première fois) : bouton « Créer / initialiser ce préfixe » → lance `wineboot -i`
3. **Jouer** : bouton Jouer (fiche du jeu ou de la bibliothèque) ; **Arrêter** envoie `wineserver -k`
4. **Paramètres** : binaire Wine par défaut, dossier parent des préfixes

## Architecture du code

```
src/main.cpp               point d'entrée Qt (et mode --gamepad-overlay)
src/gamemodel.{h,cpp}      modèle de bibliothèque (QAbstractListModel)
src/gamemanager.{h,cpp}    logique : JSON, QProcess/wine/proton, wineserver, préfixes, environnement des jeux
src/virtualgamepad.{h,cpp} manette uinput, overlay layer-shell, disposition (JSON)
src/phonefeatures.{h,cpp}  vibrations (retour de force → vibreur) et mouvement (gyroscope / inclinaison → sticks)
src/phonehardware.{h,cpp}  capteurs IIO et vibreur du téléphone, sans dépendance à Qt
qml/                       UI Kirigami (bibliothèque, fiche jeu, édition, paramètres, GamepadOverlay)
winewayland/               patch du pilote Wayland de Wine (rotation, tactile, plafond de résolution)
win32u/                    patchs win32u (proportions, FSR forcé)
.github/workflows/         build du paquet, de winewayland.so et de win32u.so
packaging/                 PKGBUILD, scriptlets pacman, nettoyage, règles udev
ci/                        build et test du paquet
tests/                     tests (ctest)
assets/                    icône SVG, .desktop, metainfo (AppStream)
```

## Limitations connues

- Les jeux lancés sont suivis par le launcher : si celui-ci est fermé, les processus enfants sont arrêtés (limite QProcess ; une version détachée est prévue)
- Pas encore de téléchargement automatique des runners (Wine-GE, GE-Proton à extraire manuellement), ni de winetricks graphique
- Non packagé Flatpak ; sous Flatpak, le lancement de Wine hôte nécessiterait `flatpak-spawn --host`

## Feuille de route

- [ ] Détachement propre des processus à la fermeture du launcher
- [ ] Gestion des runners (Wine-GE / Proton téléchargeables, comme Lutris)
- [ ] Intégration winetricks (VC++ redist, fonts…)
- [ ] Packaging Flatpak + opensuse kiwi
- [ ] Traductions (i18n KF6)

## Statut

Version 0.2.x, testée sur un Xiaomi 12T Pro (ALARM, Plasma Mobile, GE-Proton aarch64). La branche `oneplus8` adapte les paliers de résolution à une dalle 20:9 (OnePlus 8, 1080×2400) et ajoute à la manette la transparence, les boutons L3/R3, l'ajout/suppression de boutons, un pavé tactile de caméra et l'option « Manette uniquement ». Les options Wayland, tactile, résolution maximale et FSR demandent les fichiers Wine modifiés (`winewayland.so`, `win32u.so`), à copier à la main dans GE-Proton ; le reste fonctionne avec un Proton standard. Retours de compilation et rapports de bug bienvenus.

## Licence

[MIT](LICENSE) — © 2026 rakhenmanoa

## Affichage et graphisme (onglet de la fiche du jeu)

Réglages par jeu, enregistrés automatiquement :

- **Démarrer en plein écran** et **Wayland** : avec Wayland, le jeu tourne avec `PROTON_ENABLE_WAYLAND=1`, sans sway ; en plein écran l'image est pivotée par Wine (`WINE_WAYLAND_ROTATE`, sens réglable avec `WML_ROTATION=left|inverted`) et garde ses proportions (`WINE_WAYLAND_KEEP_ASPECT`).
- **Tactile émulé en souris** : le premier doigt déplace le curseur et clique (`WINE_WAYLAND_TOUCH_MOUSE`).
- **Résolution maximale vue par le jeu** : aucune limite, puis des paliers calculés depuis votre dalle (côté court et ratio de l'écran conservés) : sur un OnePlus 8 (1080×2400) ils valent 2400×1080, 2000×900, 1800×810, 1600×720, 1200×540 et 800×360, avec en plus la taille logique de Plasma ; plafonne la résolution d'écran annoncée à Wine (`WINE_WAYLAND_MAX_HEIGHT`) pour que les jeux qui s'adaptent à l'écran rendent plus petit.
- **Agrandissement FSR** : quand le jeu rend plus petit que l'écran, l'image est agrandie en FSR 1 plutôt qu'étirée (`WINE_FULLSCREEN_FORCE_FSHACK` + `WINE_FULLSCREEN_FSR`).
- **OpenGL via Zink**, **Manette à l'écran** (voir plus bas ; seulement en plein écran).
- **Manette uniquement** : l'overlay de la manette capte tout l'écran, le jeu ne reçoit plus aucun appui tactile en dehors des boutons de la manette à l'écran (le clavier et la souris physiques ne sont pas concernés). Utile quand la manette suffit et que la paume ou la poche déclenche des touches.

Les options Wayland, tactile, résolution maximale et FSR demandent les fichiers Wine modifiés, à copier à la main dans GE-Proton aarch64 : [`winewayland.so`](winewayland/README.md) (rotation, tactile, plafond de résolution) et [`win32u.so`](win32u/README.md) (proportions, FSR). Ils sont compilés par les workflows GitHub Actions `build-winewayland.yml` et `build-win32u.yml` (déclenchés sur les branches `feature/**` ou à la demande) ; les artefacts se téléchargent dans la page du run.

## Manette à l'écran

Option par jeu (« Manette à l'écran » dans les réglages du jeu) : une manette tactile (sticks, croix, ABXY, L/R/ZL/ZR, clics de stick L3/R3, −/Home/+) est superposée au jeu et présentée à Wine comme une manette Xbox 360 virtuelle (uinput). Elle tourne dans un processus séparé (`wine-mobile-launcher --gamepad-overlay`), posé dans une couche layer-shell (paquet `layer-shell-qt`) pour rester au-dessus du plein écran, et pivoté comme le jeu en mode paysage.

Le bouton ⌂ ramène à l'accueil de Plasma (le jeu continue) ; A et B suivent la disposition Nintendo (A à droite, B en bas).

**Disposition personnalisable** : le bouton « Modifier la disposition des boutons… » (onglet Affichage et graphisme) ouvre l'éditeur par-dessus le lanceur ; la case « Éditer la disposition au prochain lancement » l'ouvre dans le jeu. L'éditeur s'ouvre sur fond noir quadrillé de bleu (mailles carrées d'environ 93 px sur une dalle 1080×2400, axes au centre) pour placer et aligner les contrôles au doigt. On glisse chaque contrôle (croix, sticks, L3, R3, A, B, X, Y, ZL, L, ZR, R, −, ⌂, +), on le sélectionne puis **− / +** change sa taille (0,5× à 2×), **Réinitialiser** revient à la disposition par défaut. Le curseur **Transparence** règle l'opacité de toute la manette (15 % à 100 %) ; la valeur choisie s'applique en jeu, l'éditeur garde 50 % minimum pour rester manipulable. **+ Bouton** ouvre une palette (A, B, X, Y, L, R, L3, R3, −, +) : la fonction touchée ajoute un bouton au centre de l'écran, à placer et dimensionner comme les autres — utile pour un second bouton de saut ou de visée près du pouce droit. **Pavé tactile** (même palette) ajoute une zone sous le pouce droit, pensée pour la caméra des jeux FPS et RPG : l'origine du geste est le point où le doigt se pose (pas le centre du pavé), et plus le doigt s'en éloigne vers le bord, plus la caméra tourne vite — donc on démarre où le pouce tombe, sans avoir à viser le centre (un anneau montre le point de départ, un point bleu le contact). Si le doigt sort du pavé sans être relâché, la direction courante est maintenue à vitesse constante — pratique pour les grands balayages. Le curseur **Sensibilité du pavé**, juste sous la transparence, règle le gain : à ×1 la vitesse maximale est atteinte au bord du pavé, à ×1,5 (défaut) à 70 % de la course jusqu'au bord, à ×4 dès 34 % (×0,25 à ×4 ; il n'apparaît que si un pavé est sur l'écran). **Supprimer** retire le contrôle sélectionné (un bouton ajouté disparaît, un contrôle d'origine est masqué et réapparaît en édition, en transparence) ; **Tout afficher** remet tous les contrôles d'origine. Le tout est enregistré dans `~/.config/wine-mobile-launcher/gamepad-layout.json` (`opacity`, `trackpadSensitivity`, `hidden`, `extra`) : c'est la disposition commune à tous les jeux. La case **Disposition de manette propre à ce jeu** (au-dessus du bouton d'édition) donne au jeu son propre fichier `~/.config/wine-mobile-launcher/gamepad-layouts/<jeu>.json` : il démarre comme une copie de la disposition commune, puis évolue séparément (utile quand un jeu a besoin d'une autre place pour la caméra ou les gâchettes). Le fichier du jeu est supprimé avec le jeu.

### Vibrations et mouvement du téléphone

Deux options par jeu, sous « Manette à l'écran » (elles vivent dans le processus overlay, qui possède la manette virtuelle) :

- **Vibrations du jeu sur le téléphone** : la manette virtuelle annonce `FF_RUMBLE` comme une vraie manette Xbox 360. Quand le jeu (XInput, via winebus) lance un effet, le moteur de vibration du téléphone vibre avec la force demandée. Le vibreur est cherché dans l'ordre : un périphérique evdev à retour de force qui n'est pas une manette (`FF_RUMBLE`, sinon `FF_CONSTANT`, sinon `FF_PERIODIC`), puis une LED `vibrator` (`duration` + `activate`), puis une LED à `brightness`. `PHONE_HAPTICS_DEVICE=/dev/input/eventN` (ou `/sys/class/leds/<nom>`) impose un périphérique. Règle udev `70-wml-haptics.rules` pour l'accès.
- **Mouvement du téléphone** : *Gyroscope → stick droit* (la vitesse de rotation du téléphone pilote le stick, pour viser) ou *Inclinaison → stick gauche* (pencher à gauche / droite, comme un volant). Accéléromètre et gyroscope sont lus dans `/sys/bus/iio/devices` (avec `mount_matrix`) à 100 Hz ; si le noyau n'expose aucun capteur IIO (téléphones Qualcomm dont les capteurs passent par le SLPI, comme le Xiaomi 12T Pro), le lanceur lit `ssccli --sensor accelerometer` et `--sensor gyroscope` de libssc (`ssccli` et `stdbuf` doivent être installés). Le sens suit la rotation du jeu ; un stick tactile touché passe devant le mouvement. Sensibilité réglable.

Ce que le lanceur a trouvé (capteurs, vibreur, ou périphériques refusés) est écrit dans le journal au lancement du jeu.

Les requêtes de retour de force sont toujours traitées par l'overlay, même sans vibreur : sinon le jeu resterait bloqué dans l'appel qui envoie l'effet.

Prérequis : accès à `/dev/uinput` (règle udev `70-wml-uinput.rules` fournie ; recharger udev ou se reconnecter) et le module `uinput`.

Les réglages d'un jeu et les paramètres généraux sont enregistrés automatiquement (plus de bouton « Enregistrer »).
