# AGENTS.md — Wine Mobile Launcher

Lanceur Wine pour Plasma Mobile (Qt 6 / QML / Kirigami). Réglages par jeu dans
`~/.local/share/wine-mobile-launcher/library.json`, disposition de la manette
tactile dans `~/.config/wine-mobile-launcher/gamepad-layout.json`.

## Compiler et tester

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

- Tests unitaires : ctest (`tests/`). Les helpers testables sans Qt Gui vivent
  dans des en-têtes purs (`src/argsplit.h`, `src/protonpaths.h`,
  `src/resolutionpresets.h`) : les tests les incluent directement.
- Vérification QML (sans build complet) : `qmllint qml/*.qml`. Les
  avertissements « Unqualified access » sur `pad`, `overlayRotation`, etc. sont
  normaux (context properties injectées par `src/main.cpp`).
- Le test `qml_smoke` lance le binaire avec `--smoke-test` (plateforme offscreen).
- CI : le workflow `Build` part sur les pushes `main` **et `oneplus8`** (plus
  `workflow_dispatch`) : lint, compilation x86_64 + aarch64, `ctest`, paquet
  pacman puis installation/désinstallation. Pas besoin de pull request.
- Piège rencontré en CI : comparer des libellés accentués avec `QLatin1String`
  (ou `QLatin1Char('×')`) casse — l'UTF-8 du source est relu en Latin-1.
  Utiliser `QStringLiteral` / `QString`.

## Conventions

- Code, commentaires et messages d'interface en français.
- Une nouvelle option par jeu = un champ `WineGame` + rôle dans `GameModel` +
  lecture/écriture JSON dans `GameManager` (loadLibrary/saveLibrary,
  addGame/updateGame) + réglage QML dans `qml/EditGamePage.qml`.
- Les options Wayland sont transmises par variables d'environnement dans
  `GameManager::launchGame` (`WINE_WAYLAND_*`, `PROTON_ENABLE_WAYLAND`, …) ;
  ces variables demandent les `.so` patchés (`winewayland/`, `win32u/`).
- L'overlay de la manette est un processus séparé :
  `wine-mobile-launcher --gamepad-overlay <rotation> [--vibration]
  [--motion <mode> <sensibilité>] [--edit|--standalone] [--pad-only]
  [--layout <jeu>]`.
  `--layout` choisit le profil de disposition : absent = disposition commune
  (`gamepad-layout.json`), sinon `gamepad-layouts/<jeu>.json` (voir
  `src/gamepadlayout.h`, chemins calculés et testés). Un profil de jeu encore
  vide est initialisé à partir de la disposition commune au premier chargement.
- Pour ajouter un contrôle à la manette : le déclarer dans `content`, l'ajouter
  à `win.controlList`, lui donner un `key` stable et un `DragHandle`
  (`qml/GamepadOverlay.qml`).
- L'éditeur de disposition s'affiche sur un fond noir et une grille bleue
  (`editBackdrop`, maille = 0,6 « unit » arrondie, une ligne sur quatre plus
  marquée, axes au centre) : le repère est tourné comme `content` pour garder
  des mailles carrées à l'écran.

## Branche `oneplus8` — feuille de route

Cible : OnePlus 8 (dalle 1080×2400, ratio 20:9) sur Arch Linux ARM / Plasma
Mobile. Chaque point est un commit séparé.

1. **Résolutions au ratio de l'écran.** Les paliers de « Résolution maximale
   vue par le jeu » sont calculés depuis l'écran réel (côté court et ratio,
   `src/resolutionpresets.h`) au lieu d'une liste 16:9 figée : 2400×1080,
   2000×900, 1800×810, 1600×720, 1200×540, 800×360 sur un OnePlus 8. La valeur
   `WINE_WAYLAND_MAX_HEIGHT` reste un plafond de côté court ; le pilote Wayland
   patché conserve les proportions de la dalle.
2. **Transparence de la manette.** Clé `opacity` (0,15–1) du JSON de
   disposition, curseur dans l'éditeur, appliquée en jeu.
3. **Boutons L3 / R3.** `BTN_THUMBL` (0x13d) / `BTN_THUMBR` (0x13e), contrôles
   `l3` / `r3` (déjà déclarés côté uinput).
4. **Ajout / suppression de boutons.** Clés `extra` (liste de boutons
   ajoutés) et `hidden` (contrôles par défaut masqués) du JSON ; palette de
   fonctions dans l'éditeur.
5. **Pavé tactile.** Contrôle `trackpad` (ajouté via la palette) : le
   déplacement du doigt dévie le stick droit puis recentre, alternative au
   stick droit pour la caméra (FPS/RPG). Pilotage **par position depuis le point
   d'appui** : à l'appui l'origine du stick est posée sous le doigt, puis la
   déflexion vaut `(distance à l'origine / course − zone morte) / (1 − zone morte)
   × gain`, où la course est la distance de l'origine au bord du pavé dans la
   direction du doigt (minimum 20 % de la hauteur). Zone morte 0,10, gain = clé
   `trackpadSensitivity` (0,25–4, défaut 1,5) ; hors du pavé, doigt toujours
   appuyé, la direction courante est maintenue à pleine vitesse. Réglage par le
   curseur « Sensibilité du pavé » de l'éditeur, sous la transparence.
6. **Manette uniquement.** Option par jeu `gamepadOnly` : l'overlay capte tout
   l'écran (masque d'entrée plein écran) et le jeu ne reçoit plus aucun appui
   tactile hors manette (`--pad-only`).
