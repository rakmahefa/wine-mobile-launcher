import QtQuick
import QtQuick.Window

// Manette à l'écran : fenêtre plein écran transparente (couche overlay) dont seuls
// les boutons reçoivent les touches ; le reste de l'écran traverse l'overlay.
// Codes : constantes du noyau Linux (linux/input-event-codes.h).
Window {
    id: win

    readonly property int btnSouth: 0x130
    readonly property int btnEast: 0x131
    readonly property int btnNorth: 0x133
    readonly property int btnWest: 0x134
    readonly property int btnTL: 0x136
    readonly property int btnTR: 0x137
    readonly property int btnSelect: 0x13a
    readonly property int btnStart: 0x13b
    readonly property int btnMode: 0x13c
    readonly property int btnThumbL: 0x13d
    readonly property int btnThumbR: 0x13e
    readonly property int absX: 0x00
    readonly property int absY: 0x01
    readonly property int absZ: 0x02
    readonly property int absRX: 0x03
    readonly property int absRY: 0x04
    readonly property int absRZ: 0x05
    readonly property int absHatX: 0x10
    readonly property int absHatY: 0x11

    // Les contrôles vivent dans un repère « paysage » tourné comme le jeu
    readonly property bool turned: overlayRotation === 90 || overlayRotation === 270
    // Disposition personnalisée : mode édition (lancé depuis la fiche du jeu) ou jeu
    // overlayEdit : démarre en mode édition ; overlayStandalone : éditeur seul (« Terminer » quitte),
    // sinon « Terminer » passe en mode jeu (édition au lancement du jeu).
    property bool editMode: overlayEdit
    // Manette uniquement (option du jeu) : l'overlay capte tout l'écran et le jeu
    // ne reçoit plus aucun appui tactile en dehors des boutons de la manette.
    readonly property bool padOnly: overlayPadOnly
    readonly property real unit: Math.max(48, Math.min(content.width, content.height) / 7)
    readonly property var controlList: [dpad, leftStick, rightStick, bA, bB, bX, bY, zl, l, zr, r,
                                         l3, r3, selectBtn, homeBtn, startBtn]
    // Palette de l'éditeur : fonctions qu'on peut ajouter comme bouton
    readonly property var paletteEntries: [
        { kind: "button", code: btnSouth, label: "A" },
        { kind: "button", code: btnEast, label: "B" },
        { kind: "button", code: btnNorth, label: "X" },
        { kind: "button", code: btnWest, label: "Y" },
        { kind: "button", code: btnTL, label: "L" },
        { kind: "button", code: btnTR, label: "R" },
        { kind: "button", code: btnThumbL, label: "L3" },
        { kind: "button", code: btnThumbR, label: "R3" },
        { kind: "button", code: btnSelect, label: "−" },
        { kind: "button", code: btnStart, label: "+" },
        { kind: "trackpad", code: -1, label: "Pavé tactile" }
    ]
    property bool paletteOpen: false

    flags: Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus | Qt.WindowStaysOnTopHint
    color: "transparent"
    visible: true
    visibility: Window.FullScreen

    Component.onCompleted: {
        pad.setupOverlay(win)
        content.layout = pad.loadLayout()
        content.extras = content.layout.extra || []
        content.hiddenKeys = content.layout.hidden || []
        Qt.callLater(updateMask)
    }

    function updateMask() {
        if (win.padOnly) {
            pad.setInputMask(win, [{ x: 0, y: 0, w: win.width, h: win.height }])
            return
        }
        const rects = []
        for (let i = 0; i < content.children.length; ++i) {
            const c = content.children[i]
            if (!c.touchZone || !c.visible)
                continue
            // deux coins opposés dans le repère de la fenêtre (le contenu peut être pivoté)
            const p0 = c.mapToItem(null, 0, 0)
            const p1 = c.mapToItem(null, c.width, c.height)
            rects.push({x: Math.min(p0.x, p1.x), y: Math.min(p0.y, p1.y),
                        w: Math.abs(p1.x - p0.x), h: Math.abs(p1.y - p0.y)})
        }
        pad.setInputMask(win, rects)
    }
    onWidthChanged: Qt.callLater(updateMask)
    onHeightChanged: Qt.callLater(updateMask)

    // La fenêtre layer-shell reçoit sa taille et les positions des contrôles après coup : on
    // recalcule le masque (zone qui capte les touches) quelques fois au démarrage.
    Timer { interval: 300; running: true; onTriggered: win.updateMask() }
    Timer { interval: 1500; running: true; onTriggered: win.updateMask() }

    // Fond de l'éditeur : noir opaque + grille bleue à mailles carrées, dans le même
    // repère tourné que les contrôles (les mailles restent donc carrées à l'écran).
    Item {
        id: editBackdrop
        anchors.centerIn: parent
        width: win.turned ? win.height : win.width
        height: win.turned ? win.width : win.height
        rotation: overlayRotation
        visible: win.editMode
        z: -1
        // Maille : environ 0,6 « unit », arrondie au pixel
        readonly property int cell: Math.max(24, Math.round(win.unit * 0.6))
        Rectangle {
            anchors.fill: parent
            color: "black"
        }
        Repeater {
            model: Math.ceil(editBackdrop.width / editBackdrop.cell) + 1
            delegate: Rectangle {
                x: index * editBackdrop.cell
                width: index % 4 === 0 ? 2 : 1
                height: editBackdrop.height
                color: index % 4 === 0 ? "#553daee9" : "#2b3daee9"
            }
        }
        Repeater {
            model: Math.ceil(editBackdrop.height / editBackdrop.cell) + 1
            delegate: Rectangle {
                y: index * editBackdrop.cell
                width: editBackdrop.width
                height: index % 4 === 0 ? 2 : 1
                color: index % 4 === 0 ? "#553daee9" : "#2b3daee9"
            }
        }
        // Axes du centre, pour placer les contrôles par symétrie
        Rectangle {
            x: editBackdrop.width / 2 - 1
            width: 2
            height: editBackdrop.height
            color: "#8c3daee9"
        }
        Rectangle {
            y: editBackdrop.height / 2 - 1
            width: editBackdrop.width
            height: 2
            color: "#8c3daee9"
        }
    }

    Item {
        id: content

        anchors.centerIn: parent
        width: win.turned ? win.height : win.width
        height: win.turned ? win.width : win.height
        rotation: overlayRotation
        // Transparence réglée dans l'éditeur (clé « opacity » du JSON). Pendant
        // l'édition on garde 50 % minimum pour rester manipulable ; la valeur
        // choisie s'applique telle quelle en jeu.
        readonly property real padOpacity: layout.opacity !== undefined
                                           ? Math.max(0.15, Math.min(1, layout.opacity)) : 1
        opacity: win.editMode ? Math.max(0.5, padOpacity) : padOpacity
        onWidthChanged: Qt.callLater(win.updateMask)
        onHeightChanged: Qt.callLater(win.updateMask)
        Component.onCompleted: Qt.callLater(win.updateMask)

        // Positions et tailles personnalisées : { <clé>: {x, y, s} } (x, y : centre du
        // contrôle en fraction de l'écran, s : facteur de taille propre au contrôle)
        property var layout: ({})
        property string selected: ""
        function posX(key, w, def) {
            const p = layout[key]
            return p && p.x !== undefined ? p.x * width - w / 2 : def
        }
        function posY(key, h, def) {
            const p = layout[key]
            return p && p.y !== undefined ? p.y * height - h / 2 : def
        }
        function scaleOf(key) {
            const p = layout[key]
            return p && p.s > 0 ? p.s : 1
        }
        // Sensibilité du pavé tactile (clé « trackpadSensitivity » du JSON) :
        // gain appliqué à la distance doigt/centre (0,25 = lent, 4 = vif). À 1 la
        // déflexion est maximale au bord du pavé, à 1,5 elle l'est à 70 % du rayon.
        readonly property real padSensitivity: layout.trackpadSensitivity !== undefined
                                               ? Math.max(0.25, Math.min(4, layout.trackpadSensitivity))
                                               : 1.5
        // Le réglage ne sert que s'il y a un pavé tactile sur l'écran.
        readonly property bool hasTrackpad: extras.some(e => e.kind === "trackpad")
        // Boutons ajoutés dans l'éditeur : { id, kind, code, label } (clé « extra »)
        property var extras: []
        // Contrôles par défaut masqués (clé « hidden »)
        property var hiddenKeys: []
        function isHidden(key) { return hiddenKeys.indexOf(key) >= 0 }
        function itemFor(key) {
            for (let i = 0; i < win.controlList.length; ++i)
                if (win.controlList[i].key === key)
                    return win.controlList[i]
            return null
        }
        // Ajoute un contrôle de la palette au centre de l'écran
        function addExtra(kind, code, label) {
            const l = Object.assign({}, layout)
            const list = (l.extra || []).slice()
            let n = 1
            while (list.some(e => e.id === "e" + n))
                ++n
            const id = "e" + n
            list.push({ id: id, kind: kind, code: code, label: label })
            extras = list
            l.extra = list
            l["extra:" + id] = kind === "trackpad" ? { x: 0.78, y: 0.62 } : { x: 0.5, y: 0.5 }
            layout = l
            selected = "extra:" + id
            commit()
        }
        // Supprime le contrôle sélectionné : bouton ajouté retiré, contrôle par
        // défaut masqué (il réapparaît en édition pour pouvoir être remis).
        function removeSelected() {
            if (selected === "")
                return
            const key = selected
            const l = Object.assign({}, layout)
            if (key.indexOf("extra:") === 0) {
                const id = key.substring("extra:".length)
                const list = extras.filter(e => e.id !== id)
                extras = list
                l.extra = list
            } else {
                if (hiddenKeys.indexOf(key) < 0) {
                    hiddenKeys = hiddenKeys.concat([key])
                    l.hidden = hiddenKeys
                }
            }
            delete l[key]
            layout = l
            selected = ""
            commit()
        }
        function unhideAll() {
            hiddenKeys = []
            const l = Object.assign({}, layout)
            delete l.hidden
            layout = l
            commit()
        }
        function setCenter(key, cx, cy) {
            const l = Object.assign({}, layout)
            l[key] = Object.assign({}, layout[key] || {}, {
                x: Math.max(0, Math.min(1, cx)), y: Math.max(0, Math.min(1, cy)) })
            layout = l
        }
        // Change la taille du contrôle sélectionné en gardant son centre
        function setScaleOf(key, v) {
            const cur = Object.assign({}, layout[key] || {})
            if (cur.x === undefined) {
                const it = itemFor(key)
                if (!it)
                    return
                cur.x = (it.x + it.width / 2) / width
                cur.y = (it.y + it.height / 2) / height
            }
            const l = Object.assign({}, layout)
            cur.s = Math.max(0.5, Math.min(2, v))
            l[key] = cur
            layout = l
            commit()
        }
        // Transparence de toute la manette (0,15 = très discrète, 1 = opaque).
        function setOpacity(v) {
            const l = Object.assign({}, layout)
            l.opacity = Math.max(0.15, Math.min(1, v))
            layout = l
        }
        // Sensibilité du pavé tactile (0,25 = lent, 4 = vif), arrondie au centième
        // pour garder un JSON stable.
        function setPadSensitivity(v) {
            const l = Object.assign({}, layout)
            l.trackpadSensitivity = Math.round(Math.max(0.25, Math.min(4, v)) * 100) / 100
            layout = l
        }
        // Affichage « ×2 » ou « ×1,25 » dans le curseur
        function sensitivityText() {
            return "×" + (Math.round(padSensitivity * 100) / 100).toString().replace(".", ",")
        }
        function commit() {
            pad.saveLayout(layout)
            Qt.callLater(win.updateMask)
        }

        // Poignée d'édition commune : glisser le contrôle sous le doigt, le
        // sélectionner (taille, suppression). Visible seulement en édition.
        component DragHandle: MultiPointTouchArea {
            id: handle
            anchors.fill: parent
            z: 10
            visible: win.editMode
            enabled: win.editMode
            maximumTouchPoints: 1
            property string controlKey
            property real offX: 0
            property real offY: 0
            function start(p) {
                const c = handle.mapToItem(content, p.x, p.y)
                offX = c.x - (handle.parent.x + handle.parent.width / 2)
                offY = c.y - (handle.parent.y + handle.parent.height / 2)
            }
            function drag(p) {
                const c = handle.mapToItem(content, p.x, p.y)
                content.setCenter(handle.controlKey,
                                  (c.x - offX) / content.width,
                                  (c.y - offY) / content.height)
            }
            onPressed: (points) => { content.selected = handle.controlKey; start(points[0]) }
            onUpdated: (points) => drag(points[0])
            onReleased: content.commit()
            onCanceled: content.commit()
            Rectangle {
                anchors.fill: parent
                color: "#223daee9"
                border.color: content.selected === handle.controlKey ? "#ffffffff" : "#ffffb300"
                border.width: content.selected === handle.controlKey ? 5 : 3
                radius: 8
            }
        }

        // ----- bouton rond / pastille générique -----
        component PadButton: Rectangle {
            id: btn
            property string label
            property int code
            property string key
            readonly property real k: content.scaleOf(key)
            property bool touchZone: true
            property bool pressed: false
            visible: win.editMode || !content.isHidden(key)
            opacity: content.isHidden(key) ? 0.4 : 1
            width: win.unit * 0.9 * k
            height: width
            radius: width / 2
            color: pressed ? "#cc3daee9" : "#66202428"
            border.color: "#aaffffff"
            border.width: 2
            Text {
                anchors.centerIn: parent
                text: btn.label
                color: "white"
                font.bold: true
                font.pixelSize: btn.width * 0.38
            }
            MultiPointTouchArea {
                enabled: !win.editMode
                anchors.fill: parent
                anchors.margins: -win.unit * 0.15
                maximumTouchPoints: 1
                onPressed: { btn.pressed = true; pad.button(btn.code, true) }
                onReleased: { btn.pressed = false; pad.button(btn.code, false) }
                onCanceled: { btn.pressed = false; pad.button(btn.code, false) }
            }
            DragHandle { controlKey: btn.key }
        }

        // Gâchette (ZL/ZR analogiques) ou épaule (L/R numériques)
        component Shoulder: Rectangle {
            id: sh
            property string label
            property int code
            property string key
            property int axisCode: -1
            property bool touchZone: true
            property bool pressed: false
            visible: win.editMode || !content.isHidden(key)
            opacity: content.isHidden(key) ? 0.4 : 1
            readonly property real k: content.scaleOf(key)
            width: win.unit * 1.5 * k
            height: win.unit * 0.7 * k
            radius: height / 3
            color: pressed ? "#cc3daee9" : "#66202428"
            border.color: "#aaffffff"
            border.width: 2
            Text {
                anchors.centerIn: parent
                text: sh.label
                color: "white"
                font.bold: true
                font.pixelSize: sh.height * 0.45
            }
            MultiPointTouchArea {
                enabled: !win.editMode
                anchors.fill: parent
                maximumTouchPoints: 1
                function set(on) {
                    sh.pressed = on
                    if (sh.axisCode >= 0)
                        pad.axis(sh.axisCode, on ? 1 : 0)
                    else
                        pad.button(sh.code, on)
                }
                onPressed: set(true)
                onReleased: set(false)
                onCanceled: set(false)
            }
            DragHandle { controlKey: sh.key }
        }

        // Petits boutons Sélection / Accueil / Start
        component SmallButton: Rectangle {
            id: sm
            property string label
            property int code
            property string key
            property bool touchZone: true
            property bool pressed: false
            property bool isHome: false
            visible: win.editMode || !content.isHidden(key)
            opacity: content.isHidden(key) ? 0.4 : 1
            readonly property real k: content.scaleOf(key)
            width: win.unit * 0.95 * k
            height: win.unit * 0.5 * k
            radius: height / 2
            color: pressed ? "#cc3daee9" : "#66202428"
            border.color: "#aaffffff"
            border.width: 2
            Text {
                anchors.centerIn: parent
                text: sm.label
                color: "white"
                font.pixelSize: sm.height * 0.45
            }
            MultiPointTouchArea {
                enabled: !win.editMode
                anchors.fill: parent
                anchors.margins: -win.unit * 0.1
                maximumTouchPoints: 1
                onPressed: { sm.pressed = true; if (!sm.isHome) pad.button(sm.code, true) }
                onReleased: { sm.pressed = false; if (sm.isHome) pad.goHome(); else pad.button(sm.code, false) }
                onCanceled: { sm.pressed = false; if (!sm.isHome) pad.button(sm.code, false) }
            }
            DragHandle { controlKey: sm.key }
        }

        // Stick analogique
        component Stick: Rectangle {
            id: stick
            property int axisX
            property int axisY
            property string key
            property int thumbCode
            property bool touchZone: true
            visible: win.editMode || !content.isHidden(key)
            opacity: content.isHidden(key) ? 0.4 : 1
            readonly property real k: content.scaleOf(key)
            width: win.unit * 2.4 * k
            height: width
            radius: width / 2
            color: "#44202428"
            border.color: "#88ffffff"
            border.width: 2
            Rectangle {
                id: knob
                width: stick.width * 0.45
                height: width
                radius: width / 2
                color: "#aa3daee9"
                border.color: "white"
                border.width: 2
                x: (stick.width - width) / 2
                y: (stick.height - height) / 2
            }
            MultiPointTouchArea {
                enabled: !win.editMode
                anchors.fill: parent
                maximumTouchPoints: 1
                function move(p) {
                    const half = (stick.width - knob.width) / 2
                    let dx = (p.x - stick.width / 2) / half
                    let dy = (p.y - stick.height / 2) / half
                    const len = Math.hypot(dx, dy)
                    if (len > 1) { dx /= len; dy /= len }
                    knob.x = (stick.width - knob.width) / 2 + dx * half
                    knob.y = (stick.height - knob.height) / 2 + dy * half
                    pad.axis(stick.axisX, dx)
                    pad.axis(stick.axisY, dy)
                }
                function reset() {
                    knob.x = (stick.width - knob.width) / 2
                    knob.y = (stick.height - knob.height) / 2
                    pad.axis(stick.axisX, 0)
                    pad.axis(stick.axisY, 0)
                }
                onPressed: (points) => move(points[0])
                onUpdated: (points) => move(points[0])
                onReleased: reset()
                onCanceled: reset()
            }
            DragHandle { controlKey: stick.key }
        }

        // Pavé tactile (ajouté par la palette), pensé pour la caméra des FPS / RPG :
        // l'origine est le point où le doigt se pose, pas le centre du pavé. Plus le
        // doigt s'éloigne de ce point en direction du bord, plus la caméra tourne vite
        // (comme une souris dont on suivrait le déplacement) ; sorti du pavé sans être
        // relâché, la direction courante est tenue à vitesse constante.
        component Trackpad: Rectangle {
            id: padArea
            property string key
            property int axisX: win.absRX
            property int axisY: win.absRY
            property bool touchZone: true
            visible: win.editMode || !content.isHidden(key)
            readonly property real k: content.scaleOf(key)
            // Zone morte (fraction de la course) : rien ne bouge tant que le doigt
            // n'a pas assez bougé, pour ne pas dériver quand on pose le pouce.
            readonly property real deadZone: 0.10
            // Course minimale (fraction de la hauteur du pavé) : même en posant le
            // doigt près du bord, il faut un minimum de geste pour saturer, sinon la
            // caméra partirait à fond au moindre tremblement.
            readonly property real minTravel: height * 0.20
            // Gain réglé dans l'éditeur (clé « trackpadSensitivity ») : à 1 la
            // déflexion est maximale au bord du pavé, au-delà elle sature avant.
            readonly property real gain: content.padSensitivity
            property bool held: false
            property real originX: width / 2
            property real originY: height / 2
            property real dotX: width / 2
            property real dotY: height / 2
            width: win.unit * 3.2 * k
            height: win.unit * 2.1 * k
            radius: win.unit * 0.18 * k
            color: "#331b1e22"
            border.color: "#77ffffff"
            border.width: 2

            function center() {
                pad.axis(axisX, 0)
                pad.axis(axisY, 0)
            }
            // Course, en pixels, entre l'origine et le bord du pavé dans la direction
            // du doigt (intersection rayon / rectangle), avec un minimum.
            function travelDistance(dx, dy, dist) {
                const adx = Math.abs(dx)
                const ady = Math.abs(dy)
                let t = Infinity
                if (adx > 0.0001)
                    t = Math.min(t, (dx > 0 ? width - originX : originX) / adx)
                if (ady > 0.0001)
                    t = Math.min(t, (dy > 0 ? height - originY : originY) / ady)
                const edge = isFinite(t) ? t * dist : minTravel
                return Math.max(minTravel, edge)
            }
            function begin(p) {
                held = true
                originX = p.x
                originY = p.y
                dotX = p.x
                dotY = p.y
                center()
            }
            // Position du doigt -> déflexion : la direction part de l'origine, la
            // vitesse croît avec la distance parcourue jusqu'au bord.
            function steer(p) {
                dotX = p.x
                dotY = p.y
                const dx = p.x - originX
                const dy = p.y - originY
                const dist = Math.hypot(dx, dy)
                if (dist < 0.5) {
                    center()
                    return
                }
                const ux = dx / dist
                const uy = dy / dist
                if (p.x < 0 || p.y < 0 || p.x > width || p.y > height) {
                    // Doigt sorti du pavé mais toujours appuyé : vitesse constante dans
                    // la direction courante, tenue jusqu'au relâchement.
                    pad.axis(axisX, ux)
                    pad.axis(axisY, uy)
                    return
                }
                const mag = Math.min(1, dist / travelDistance(dx, dy, dist))
                if (mag <= deadZone) {
                    center()
                    return
                }
                const amount = Math.min(1, (mag - deadZone) / (1 - deadZone) * gain)
                pad.axis(axisX, ux * amount)
                pad.axis(axisY, uy * amount)
            }
            function release() {
                held = false
                dotX = width / 2
                dotY = height / 2
                center()
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: padArea.height * 0.06
                text: "PAVÉ"
                color: "white"
                font.bold: true
                font.pixelSize: padArea.height * 0.13
                opacity: padArea.held ? 0 : 0.4
            }
            // Point de départ du geste (l'origine du stick) et point de contact
            Rectangle {
                visible: padArea.held
                x: padArea.originX - width / 2
                y: padArea.originY - height / 2
                width: padArea.height * 0.30
                height: width
                radius: width / 2
                color: "transparent"
                border.color: "#80ffffff"
                border.width: 2
            }
            Rectangle {
                visible: padArea.held
                width: padArea.height * 0.18
                height: width
                radius: width / 2
                color: "#cc3daee9"
                border.color: "white"
                border.width: 2
                x: Math.max(0, Math.min(padArea.width - width, padArea.dotX - width / 2))
                y: Math.max(0, Math.min(padArea.height - height, padArea.dotY - height / 2))
            }
            MultiPointTouchArea {
                enabled: !win.editMode
                anchors.fill: parent
                maximumTouchPoints: 1
                onPressed: (points) => padArea.begin(points[0])
                onUpdated: (points) => padArea.steer(points[0])
                onReleased: padArea.release()
                onCanceled: padArea.release()
            }
            DragHandle { controlKey: padArea.key }
        }

        // Croix directionnelle (hat)
        Item {
            id: dpad
            property bool touchZone: true
            readonly property string key: "dpad"
            visible: win.editMode || !content.isHidden(key)
            opacity: content.isHidden(key) ? 0.4 : 1
            x: content.posX(key, width, win.unit * 0.4)
            y: content.posY(key, height, content.height - height - win.unit * 0.4)
            readonly property real k: content.scaleOf(key)
            width: win.unit * 2.6 * k
            height: width
            Rectangle {
                anchors.centerIn: parent
                width: parent.width
                height: parent.width * 0.38
                radius: height / 3
                color: "#55202428"
                border.color: "#88ffffff"
                border.width: 2
            }
            Rectangle {
                anchors.centerIn: parent
                width: parent.width * 0.38
                height: parent.width
                radius: width / 3
                color: "#55202428"
                border.color: "#88ffffff"
                border.width: 2
            }
            Rectangle {
                id: dpadMark
                visible: false
                width: parent.width * 0.3
                height: width
                radius: width / 2
                color: "#cc3daee9"
            }
            MultiPointTouchArea {
                enabled: !win.editMode
                anchors.fill: parent
                maximumTouchPoints: 1
                function set(p) {
                    const dx = p.x / dpad.width - 0.5
                    const dy = p.y / dpad.height - 0.5
                    let hx = 0, hy = 0
                    if (Math.hypot(dx, dy) > 0.12) {
                        if (Math.abs(dx) > 0.17) hx = dx > 0 ? 1 : -1
                        if (Math.abs(dy) > 0.17) hy = dy > 0 ? 1 : -1
                    }
                    pad.axis(win.absHatX, hx)
                    pad.axis(win.absHatY, hy)
                    dpadMark.visible = hx !== 0 || hy !== 0
                    dpadMark.x = dpad.width / 2 + hx * dpad.width * 0.3 - dpadMark.width / 2
                    dpadMark.y = dpad.height / 2 + hy * dpad.height * 0.3 - dpadMark.height / 2
                }
                function reset() {
                    pad.axis(win.absHatX, 0)
                    pad.axis(win.absHatY, 0)
                    dpadMark.visible = false
                }
                onPressed: (points) => set(points[0])
                onUpdated: (points) => set(points[0])
                onReleased: reset()
                onCanceled: reset()
            }
            DragHandle { controlKey: dpad.key }
        }

        // Épaules / gâchettes (côté gauche : ZL, L ; côté droit : R, ZR)
        Shoulder { id: zl; key: "zl"; label: "ZL"; axisCode: win.absZ; x: content.posX(key, width, win.unit * 0.4); y: content.posY(key, height, win.unit * 0.3) }
        Shoulder { id: l; key: "l"; label: "L"; code: win.btnTL; x: content.posX(key, width, win.unit * 0.4); y: content.posY(key, height, win.unit * 1.15) }
        Shoulder { id: zr; key: "zr"; label: "ZR"; axisCode: win.absRZ; x: content.posX(key, width, content.width - width - win.unit * 0.4); y: content.posY(key, height, win.unit * 0.3) }
        Shoulder { id: r; key: "r"; label: "R"; code: win.btnTR; x: content.posX(key, width, content.width - width - win.unit * 0.4); y: content.posY(key, height, win.unit * 1.15) }

        // Sticks : gauche au-dessus de la croix, droit sous les boutons
        Stick { id: leftStick; key: "leftStick"; axisX: win.absX; axisY: win.absY; x: content.posX(key, width, win.unit * 0.5); y: content.posY(key, height, dpad.y - height - win.unit * 0.3) }
        Stick { id: rightStick; key: "rightStick"; axisX: win.absRX; axisY: win.absRY; x: content.posX(key, width, content.width - width - win.unit * 0.5); y: content.posY(key, height, content.height - height - win.unit * 0.4) }

        // Clics de stick (L3 / R3) : boutons séparés, un appui sur le stick servant au déplacement
        SmallButton { id: l3; key: "l3"; label: "L3"; code: win.btnThumbL
            x: content.posX(key, width, leftStick.x + leftStick.width + win.unit * 0.25)
            y: content.posY(key, height, leftStick.y + leftStick.height / 2 - height / 2) }
        SmallButton { id: r3; key: "r3"; label: "R3"; code: win.btnThumbR
            x: content.posX(key, width, rightStick.x - width - win.unit * 0.25)
            y: content.posY(key, height, rightStick.y + rightStick.height / 2 - height / 2) }

        // Boutons ABXY : quatre contrôles indépendants (disposition Nintendo : A à droite, B en bas,
        // X en haut, Y à gauche ; codes Xbox : A = SOUTH, B = EAST). Positions par défaut en losange.
        readonly property real faceSize: win.unit * 2.9
        readonly property real faceX: content.width - faceSize - win.unit * 0.4
        readonly property real faceY: content.height - win.unit * 2.4 - win.unit * 0.4 - faceSize - win.unit * 0.2
        PadButton { id: bX; key: "btnX"; label: "X"; code: win.btnNorth
            x: content.posX(key, width, content.faceX + content.faceSize / 2 - width / 2)
            y: content.posY(key, height, content.faceY) }
        PadButton { id: bB; key: "btnB"; label: "B"; code: win.btnEast
            x: content.posX(key, width, content.faceX + content.faceSize / 2 - width / 2)
            y: content.posY(key, height, content.faceY + content.faceSize - win.unit * 0.9) }
        PadButton { id: bY; key: "btnY"; label: "Y"; code: win.btnWest
            x: content.posX(key, width, content.faceX)
            y: content.posY(key, height, content.faceY + content.faceSize / 2 - height / 2) }
        PadButton { id: bA; key: "btnA"; label: "A"; code: win.btnSouth
            x: content.posX(key, width, content.faceX + content.faceSize - win.unit * 0.9)
            y: content.posY(key, height, content.faceY + content.faceSize / 2 - height / 2) }

        // − Home +
        SmallButton { id: selectBtn; key: "select"; label: "−"; code: win.btnSelect; x: content.posX(key, width, content.width / 2 - width * 1.6); y: content.posY(key, height, content.height - height - win.unit * 0.3) }
        SmallButton { id: homeBtn; key: "home"; label: "⌂"; code: win.btnMode; isHome: true; x: content.posX(key, width, content.width / 2 - width / 2); y: content.posY(key, height, content.height - height - win.unit * 0.3) }
        SmallButton { id: startBtn; key: "start"; label: "+"; code: win.btnStart; x: content.posX(key, width, content.width / 2 + width * 0.6); y: content.posY(key, height, content.height - height - win.unit * 0.3) }

        // ----- Contrôles ajoutés dans l'éditeur (clé « extra » du JSON) -----
        Repeater {
            model: content.extras.filter(e => e.kind !== "trackpad")
            delegate: PadButton {
                required property var modelData
                key: "extra:" + modelData.id
                code: modelData.code
                label: modelData.label
                x: content.posX(key, width, content.width / 2 - width / 2)
                y: content.posY(key, height, content.height / 2 - height / 2)
                DragHandle { controlKey: key }
            }
        }
        Repeater {
            model: content.extras.filter(e => e.kind === "trackpad")
            delegate: Trackpad {
                required property var modelData
                key: "extra:" + modelData.id
                x: content.posX(key, width, content.width / 2 - width / 2)
                y: content.posY(key, height, content.height / 2 - height / 2)
            }
        }

        component EditButton: Rectangle {
            id: eb
            property string label
            signal clicked()
            width: Math.max(win.unit * 0.8, ebText.implicitWidth + win.unit * 0.5)
            height: win.unit * 0.6
            radius: height / 2
            color: ebArea.pressed ? "#cc3daee9" : "#cc202428"
            border.color: "#ffffffff"
            border.width: 2
            Text {
                id: ebText
                anchors.centerIn: parent
                text: eb.label
                color: "white"
                font.bold: true
                font.pixelSize: eb.height * 0.45
            }
            MultiPointTouchArea {
                id: ebArea
                property bool pressed: false
                anchors.fill: parent
                maximumTouchPoints: 1
                onPressed: pressed = true
                onReleased: { pressed = false; eb.clicked() }
                onCanceled: pressed = false
            }
        }

        Column {
            id: toolbar
            property bool touchZone: win.editMode
            visible: win.editMode
            z: 20
            spacing: win.unit * 0.15
            x: (content.width - width) / 2
            y: win.unit * 0.3
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                color: "white"
                font.bold: true
                font.pixelSize: win.unit * 0.28
                text: "Glisse un contrôle pour le placer ; touche-le puis − / + pour sa taille, Supprimer pour l'enlever ; la transparence et la sensibilité du pavé s'appliquent en jeu"
            }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: win.unit * 0.15
                EditButton { label: "−"; onClicked: if (content.selected !== "") content.setScaleOf(content.selected, content.scaleOf(content.selected) / 1.1) }
                EditButton { label: "+"; onClicked: if (content.selected !== "") content.setScaleOf(content.selected, content.scaleOf(content.selected) * 1.1) }
                EditButton { label: "Supprimer"; onClicked: content.removeSelected() }
                EditButton { label: "Réinitialiser"; onClicked: { content.selected = ""; win.paletteOpen = false; content.layout = ({}); content.commit() } }
                EditButton { label: "Terminer"; onClicked: { content.selected = ""; win.paletteOpen = false; if (overlayStandalone) Qt.quit(); else { win.editMode = false; Qt.callLater(win.updateMask) } } }
            }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: win.unit * 0.15
                EditButton { label: "+ Bouton"; onClicked: win.paletteOpen = !win.paletteOpen }
                EditButton { label: "Tout afficher"; onClicked: content.unhideAll() }
            }
            // Palette : toucher une fonction ajoute un bouton au centre de l'écran
            Flow {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: win.paletteOpen
                width: win.unit * 7
                spacing: win.unit * 0.15
                Repeater {
                    model: win.paletteEntries
                    delegate: EditButton {
                        required property var modelData
                        label: modelData.label
                        onClicked: {
                            content.addExtra(modelData.kind, modelData.code, modelData.label)
                            win.paletteOpen = false
                        }
                    }
                }
            }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: win.unit * 0.15
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    color: "white"
                    font.bold: true
                    font.pixelSize: win.unit * 0.28
                    text: "Transparence"
                }
                // Curseur d'opacité : 15 % (très discrète) à 100 % (opaque).
                Item {
                    id: opacityTrack
                    anchors.verticalCenter: parent.verticalCenter
                    width: win.unit * 3
                    height: win.unit * 0.36
                    Rectangle {
                        anchors.fill: parent
                        radius: height / 2
                        color: "#66202428"
                        border.color: "#aaffffff"
                        border.width: 2
                    }
                    Rectangle {
                        width: parent.width * content.padOpacity
                        height: parent.height
                        radius: height / 2
                        color: "#cc3daee9"
                    }
                    Text {
                        anchors.centerIn: parent
                        color: "white"
                        font.bold: true
                        font.pixelSize: opacityTrack.height * 0.7
                        text: Math.round(content.padOpacity * 100) + " %"
                    }
                    MultiPointTouchArea {
                        anchors.fill: parent
                        anchors.margins: -win.unit * 0.12
                        maximumTouchPoints: 1
                        function apply(p) {
                            const x = Math.max(0, Math.min(opacityTrack.width, p.x))
                            content.setOpacity(0.15 + 0.85 * x / opacityTrack.width)
                        }
                        onPressed: (points) => apply(points[0])
                        onUpdated: (points) => apply(points[0])
                        onReleased: content.commit()
                        onCanceled: content.commit()
                    }
                }
            }
            // Curseur de sensibilité du pavé tactile : 0,25 (lent) à 4 (vif).
            // Masqué tant qu'aucun pavé n'est sur l'écran.
            Row {
                visible: content.hasTrackpad
                anchors.horizontalCenter: parent.horizontalCenter
                spacing: win.unit * 0.15
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    color: "white"
                    font.bold: true
                    font.pixelSize: win.unit * 0.28
                    text: "Sensibilité du pavé"
                }
                Item {
                    id: sensitivityTrack
                    anchors.verticalCenter: parent.verticalCenter
                    width: win.unit * 3
                    height: win.unit * 0.36
                    Rectangle {
                        anchors.fill: parent
                        radius: height / 2
                        color: "#66202428"
                        border.color: "#aaffffff"
                        border.width: 2
                    }
                    Rectangle {
                        width: parent.width * (content.padSensitivity - 0.25) / 3.75
                        height: parent.height
                        radius: height / 2
                        color: "#cc3daee9"
                    }
                    Text {
                        anchors.centerIn: parent
                        color: "white"
                        font.bold: true
                        font.pixelSize: sensitivityTrack.height * 0.7
                        text: content.sensitivityText()
                    }
                    MultiPointTouchArea {
                        anchors.fill: parent
                        anchors.margins: -win.unit * 0.12
                        maximumTouchPoints: 1
                        function apply(p) {
                            const x = Math.max(0, Math.min(sensitivityTrack.width, p.x))
                            content.setPadSensitivity(0.25 + 3.75 * x / sensitivityTrack.width)
                        }
                        onPressed: (points) => apply(points[0])
                        onUpdated: (points) => apply(points[0])
                        onReleased: content.commit()
                        onCanceled: content.commit()
                    }
                }
            }
        }
    }
}
