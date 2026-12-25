// Vespera main window — Ember look: the album cover as a warm frosted backdrop
// with floating glass panels reading over it. Responsive player | lyrics panes.
import QtQuick
import QtQuick.Layouts
import QtCore
import Vespera

Window {
    id: win
    visible: true
    width: startCompact ? 384 : 1180
    height: startCompact ? 560 : 760
    minimumWidth: 340
    minimumHeight: 400
    title: qsTr("Vespera")
    // Transparent clear colour: the backdrop paints an album-tinted ground whose
    // opacity the user controls (Style.bgOpacity), so dialing transparency down lets
    // the compositor's desktop blur show through. At bgOpacity=1 the ground is fully
    // opaque, so it looks solid on compositors without blur too.
    color: "transparent"

    property bool userCompact: startCompact
    readonly property bool compact: userCompact || width < 640
    // lyrics show when there's room AND the user hasn't hidden the pane
    readonly property bool showLyrics: !compact && width >= 900 && !Style.lyricsHidden
    // Actually on screen: visible AND the compositor is still taking frames
    // (false on a hidden workspace or special workspace — see FrameWatch).
    readonly property bool onScreen: visible && Frames.onScreen
    property bool pickerOpen: false
    property bool helpOpen: false
    property bool skyOpen: false

    // Per-mode geometry persistence (~/.config/vespera/vespera.conf).
    Settings {
        category: startCompact ? "compact" : "window"
        property alias x: win.x
        property alias y: win.y
        property alias width: win.width
        property alias height: win.height
    }

    function pushTrack() {
        if (Player.hasPlayer)
            Lyrics.setTrack(Player.artist, Player.title, Player.album, Player.length, Player.fileUrl);
        else
            Lyrics.clearTrack();
    }
    Component.onCompleted: {
        pushTrack();
        // first launch: welcome the user with the tutorial, then remember it
        if (!Style.tutorialSeen) win.helpOpen = true;
    }
    Connections {
        target: Player
        function onActiveChanged() { win.pushTrack(); }
    }
    Binding {
        target: Cava
        property: "active"
        value: win.onScreen && Player.playing
    }

    Backdrop {
        id: scene
        anchors.fill: parent
        source: Player.artUrl
        animate: win.onScreen
    }
    // What the glass panels refract: GlassPanel samples the region of this item
    // behind itself (ShaderEffectSource + MultiEffect). Panels are siblings of
    // the backdrop, never its children, so the sampling can't recurse.
    readonly property Item glassSourceItem: scene

    // ambient floating notes drifting over the whole player (in front of the
    // panels, low opacity), gated on playing + the notes toggle
    FloatingNotes {
        anchors.fill: parent
        anchors.topMargin: chrome.height
        z: 6
        animate: win.onScreen && Player.playing && Style.notesOn && !Style.reduceMotion
    }

    // top app header — also the window's drag handle, since there's no native
    // titlebar. z:10 keeps it (and its hover tooltips) above the content row.
    Item {
        id: chrome
        z: 10
        anchors { top: parent.top; left: parent.left; right: parent.right }
        height: 44

        // empty chrome space drags the window; icon hit areas below are later
        // siblings, so they win hit-testing over their own bounds
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.LeftButton
            onPressed: (m) => { if (m.button === Qt.LeftButton) win.startSystemMove(); }
        }

        Row {
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.left
            anchors.leftMargin: Theme.s4
            spacing: Theme.s2
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 9; height: 9; radius: 2; rotation: 45
                color: Style.accent
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: "vespera"
                color: Style.text
                font.family: Style.monoFamily
                font.pixelSize: Theme.fBody
                font.weight: Font.DemiBold
                font.letterSpacing: Theme.trackCaps
            }
        }

        Text {
            anchors.centerIn: parent
            // gives way to the buttons when the window is too narrow for both
            visible: Player.hasPlayer && !win.compact && win.width > 760
            text: Player.playerName
            textFormat: Text.PlainText
            color: Theme.alpha(Style.text, 0.5)
            font.family: Style.monoFamily
            font.pixelSize: Theme.fCaption
            font.letterSpacing: 1
        }

        Row {
            anchors.verticalCenter: parent.verticalCenter
            anchors.right: parent.right
            anchors.rightMargin: Theme.s4
            spacing: Theme.s3

            // sleep timer: 15 → 30 → 60 minutes → off
            ChromeIcon {
                id: sleepChrome
                width: Sleep.active ? 22 + sleepLeft.width + 4 : 22
                tip: Sleep.active ? "Sleep timer: music fades out in " + sleepLeft.text
                                  : "Sleep timer"
                onTapped: Sleep.cycle()
                Canvas {
                    id: moon
                    anchors { left: parent.left; leftMargin: 3; verticalCenter: parent.verticalCenter }
                    width: 16; height: 16
                    property bool on: Sleep.active
                    property bool hot: sleepChrome.hovered
                    onOnChanged: requestPaint()
                    onHotChanged: requestPaint()
                    onPaint: {
                        const ctx = getContext("2d");
                        ctx.reset();
                        // a crescent: one disc with another bitten out of it
                        ctx.fillStyle = on ? Style.accent : Theme.alpha(Style.text, hot ? 0.95 : 0.6);
                        ctx.beginPath(); ctx.arc(7.5, 8.5, 6, 0, Math.PI * 2); ctx.fill();
                        ctx.globalCompositeOperation = "destination-out";
                        ctx.fillStyle = "#000";
                        ctx.beginPath(); ctx.arc(10.6, 5.8, 5.2, 0, Math.PI * 2); ctx.fill();
                    }
                    Connections { target: Style; function onChanged() { moon.requestPaint(); } }
                }
                Text {
                    id: sleepLeft
                    visible: Sleep.active
                    anchors { left: moon.right; leftMargin: 3; verticalCenter: parent.verticalCenter }
                    text: Sleep.remaining > 60 ? Math.ceil(Sleep.remaining / 60) + "m" : Sleep.remaining + "s"
                    color: Style.accent
                    font.family: Style.monoFamily
                    font.pixelSize: Theme.fCaption
                }
            }

            // save the line being sung as a picture
            ChromeIcon {
                id: cardChrome
                visible: !win.compact && Player.hasPlayer
                tip: "Save lyric card"
                onTapped: Cards.save()
                Item {
                    anchors.centerIn: parent
                    width: 15; height: 15
                    readonly property color ink: Theme.alpha(Style.text, cardChrome.hovered ? 0.95 : 0.6)
                    Rectangle {
                        anchors.fill: parent
                        radius: 3; color: "transparent"
                        border.width: 1.5; border.color: parent.ink
                    }
                    Rectangle { x: 4; y: 5; width: 7; height: 1.5; color: parent.ink }
                    Rectangle { x: 4; y: 8.5; width: 4.5; height: 1.5; color: parent.ink }
                }
            }

            // the listening journal
            ChromeIcon {
                id: skyChrome
                tip: "Your night sky"
                onTapped: win.skyOpen = true
                Canvas {
                    id: starIcon
                    anchors.centerIn: parent
                    width: 16; height: 16
                    property bool hot: skyChrome.hovered
                    onHotChanged: requestPaint()
                    onPaint: {
                        const ctx = getContext("2d");
                        ctx.reset();
                        ctx.fillStyle = Theme.alpha(Style.text, hot ? 0.95 : 0.6);
                        ctx.beginPath();
                        ctx.moveTo(8, 1);
                        ctx.quadraticCurveTo(8.6, 7.4, 15, 8);
                        ctx.quadraticCurveTo(8.6, 8.6, 8, 15);
                        ctx.quadraticCurveTo(7.4, 8.6, 1, 8);
                        ctx.quadraticCurveTo(7.4, 7.4, 8, 1);
                        ctx.fill();
                    }
                    Connections { target: Style; function onChanged() { starIcon.requestPaint(); } }
                }
            }

            // help / tutorial
            ChromeIcon {
                id: helpChrome
                tip: "Help"
                onTapped: win.helpOpen = true
                Text {
                    anchors.centerIn: parent
                    text: "?"
                    color: Theme.alpha(Style.text, helpChrome.hovered ? 0.95 : 0.6)
                    font.family: Style.monoFamily
                    font.pixelSize: Theme.fBody
                    font.weight: Font.Bold
                }
            }

            // lyrics pane toggle — hide/show the lyrics bar
            ChromeIcon {
                id: lyricsChrome
                visible: !win.compact && win.width >= 900
                tip: Style.lyricsHidden ? "Show lyrics" : "Hide lyrics"
                onTapped: Style.lyricsHidden = !Style.lyricsHidden
                Item {
                    id: lyricsIcon
                    anchors.centerIn: parent
                    width: 16; height: 14
                    readonly property color ink: Theme.alpha(Style.text,
                        Style.lyricsHidden ? (lyricsChrome.hovered ? 0.6 : 0.35)
                                           : (lyricsChrome.hovered ? 0.95 : 0.7))
                    Column {
                        anchors.centerIn: parent
                        spacing: 3
                        Repeater {
                            model: [11, 16, 13]
                            Rectangle {
                                required property var modelData
                                width: modelData; height: 1.6; radius: 1
                                color: lyricsIcon.ink
                            }
                        }
                    }
                    // slash when hidden
                    Rectangle {
                        visible: Style.lyricsHidden
                        anchors.centerIn: parent
                        width: 20; height: 1.6; radius: 1; rotation: -32
                        color: lyricsIcon.ink
                    }
                }
            }

            // theme switcher — a two-tone disc (accent / accentAlt)
            ChromeIcon {
                id: themeChrome
                tip: "Themes"
                onTapped: win.pickerOpen = !win.pickerOpen
                Canvas {
                    id: themeIcon
                    anchors.centerIn: parent
                    width: 16; height: 16
                    property bool hot: themeChrome.hovered || win.pickerOpen
                    onHotChanged: requestPaint()
                    onPaint: {
                        const ctx = getContext("2d");
                        ctx.reset();
                        const c = width / 2;
                        ctx.beginPath(); ctx.arc(c, c, c - 1, -Math.PI / 2, Math.PI / 2); ctx.closePath();
                        ctx.fillStyle = Style.accent; ctx.fill();
                        ctx.beginPath(); ctx.arc(c, c, c - 1, Math.PI / 2, -Math.PI / 2); ctx.closePath();
                        ctx.fillStyle = Style.accentAlt; ctx.fill();
                        ctx.beginPath(); ctx.arc(c, c, c - 1, 0, Math.PI * 2);
                        ctx.strokeStyle = Theme.alpha(Style.text, hot ? 0.9 : 0.5);
                        ctx.lineWidth = 1.4; ctx.stroke();
                    }
                    Component.onCompleted: requestPaint()
                    Connections {
                        target: Style
                        function onChanged() { themeIcon.requestPaint(); }
                    }
                }
            }

            ChromeIcon {
                id: compactChrome
                tip: win.userCompact ? "Expand" : "Compact"
                onTapped: win.userCompact = !win.userCompact
                Rectangle {
                    anchors.centerIn: parent
                    width: win.compact ? 9 : 14
                    height: win.compact ? 9 : 14
                    radius: 2
                    color: "transparent"
                    border.width: 1.5
                    border.color: Theme.alpha(Style.text, compactChrome.hovered ? 0.9 : 0.55)
                }
            }

            ChromeIcon {
                id: minimizeChrome
                tip: "Minimize"
                onTapped: win.showMinimized()
                Rectangle {
                    anchors.centerIn: parent
                    width: 10; height: 1.5; radius: 1
                    color: Theme.alpha(Style.text, minimizeChrome.hovered ? 0.95 : 0.55)
                }
            }

            ChromeIcon {
                id: closeChrome
                tip: "Close"
                onTapped: Qt.quit()
                Canvas {
                    id: closeIcon
                    anchors.centerIn: parent
                    width: 12; height: 12
                    property bool hot: closeChrome.hovered
                    onHotChanged: requestPaint()
                    onPaint: {
                        const ctx = getContext("2d");
                        ctx.reset();
                        ctx.strokeStyle = Theme.alpha(Style.text, hot ? 0.95 : 0.55);
                        ctx.lineWidth = 1.5;
                        ctx.beginPath();
                        ctx.moveTo(1, 1); ctx.lineTo(width - 1, height - 1);
                        ctx.moveTo(width - 1, 1); ctx.lineTo(1, height - 1);
                        ctx.stroke();
                    }
                    Component.onCompleted: requestPaint()
                    Connections {
                        target: Style
                        function onChanged() { closeIcon.requestPaint(); }
                    }
                }
            }
        }
    }

    // a 22x22 chrome control: press feedback + a small hover tooltip, since
    // every chrome icon here is icon-only with no visible label
    component ChromeIcon: Item {
        id: btn
        width: 22; height: 22
        anchors.verticalCenter: parent.verticalCenter
        property string tip: ""
        readonly property alias hovered: ma.containsMouse
        default property alias content: slot.data
        signal tapped()

        scale: ma.pressed ? 0.86 : 1.0
        Behavior on scale { NumberAnimation { duration: Theme.durFast; easing.type: Easing.OutCubic } }

        Item { id: slot; anchors.fill: parent }

        MouseArea {
            id: ma
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: btn.tapped()
        }

        Rectangle {
            visible: btn.tip !== "" && ma.containsMouse
            anchors.top: parent.bottom
            anchors.topMargin: 8
            anchors.horizontalCenter: parent.horizontalCenter
            radius: Theme.rSm
            color: Theme.mix(Style.base, "#000000", 0.35)
            border.width: 1
            border.color: Theme.alpha(Style.line, 0.16)
            width: tipText.implicitWidth + Theme.s3
            height: tipText.implicitHeight + Theme.s2
            Text {
                id: tipText
                anchors.centerIn: parent
                text: btn.tip
                textFormat: Text.PlainText
                color: Style.text
                font.family: Style.monoFamily
                font.pixelSize: Theme.fCaption
            }
        }
    }

    // content — player pane | lyrics pane
    RowLayout {
        anchors {
            top: chrome.bottom
            left: parent.left
            right: parent.right
            bottom: parent.bottom
            leftMargin: win.compact ? Theme.s2 : Theme.s4
            rightMargin: win.compact ? Theme.s2 : Theme.s4
            bottomMargin: win.compact ? Theme.s2 : Theme.s4
            topMargin: Theme.s1
        }
        spacing: Theme.s4

        PlayerPane {
            Layout.fillWidth: true
            Layout.fillHeight: true
            compact: win.compact
        }

        LyricsPanel {
            id: lyricsPanel
            visible: win.showLyrics
            Layout.fillHeight: true
            Layout.preferredWidth: Math.max(300, Math.min(430, Math.round(win.width * 0.28)))
        }
    }

    NightSky {
        anchors.fill: parent
        z: 18
        open: win.skyOpen
        animate: win.onScreen
        onRequestClose: win.skyOpen = false
    }

    // theme picker overlay (above everything, incl. floating notes)
    ThemePicker {
        anchors.fill: parent
        z: 20
        open: win.pickerOpen
        onRequestClose: win.pickerOpen = false
    }

    // tutorial / help overlay (above the picker)
    HelpOverlay {
        anchors.fill: parent
        z: 30
        open: win.helpOpen
        onRequestClose: {
            win.helpOpen = false;
            Style.tutorialSeen = true;   // remember once dismissed
        }
    }

    Toast { id: toast; z: 40 }
    Connections {
        target: Cards
        function onSaved(path) { toast.show("Saved and copied: " + path); }
        function onFailed(reason) { toast.show("No card: " + reason); }
    }
    Connections {
        target: Sleep
        function onFinished() { toast.show("Good night. The music is paused."); }
    }

    // keyboard shortcuts (match the reference popup)
    Shortcut { sequence: "Space"; onActivated: Player.playPause() }
    Shortcut { sequence: "Right"; onActivated: if (Player.canSeek) Player.seekBy(5) }
    Shortcut { sequence: "Left"; onActivated: if (Player.canSeek) Player.seekBy(-5) }
    Shortcut { sequences: ["N", "Media Next"]; onActivated: Player.next() }
    Shortcut { sequences: ["P", "Media Previous"]; onActivated: Player.previous() }
    Shortcut { sequence: "Escape"; onActivated: { if (win.helpOpen) { win.helpOpen = false; Style.tutorialSeen = true; } win.pickerOpen = false; win.skyOpen = false; } }
    Shortcut { sequence: "L"; onActivated: if (win.showLyrics || Player.looping) lyricsPanel.toggleLoopCurrent() }
    Shortcut { sequence: "C"; onActivated: Cards.save() }
    Shortcut { sequence: "S"; onActivated: win.skyOpen = !win.skyOpen }
    Shortcut { sequence: "Up"; onActivated: Player.setVolume(Math.min(1, Player.volume + 0.05)) }
    Shortcut { sequence: "Down"; onActivated: Player.setVolume(Math.max(0, Player.volume - 0.05)) }
    Shortcut { sequences: ["?", "F1"]; onActivated: win.helpOpen = true }

    Connections {
        target: App
        function onToggleRequested() {
            if (win.visible) win.hide();
            else { win.show(); win.raise(); win.requestActivate(); }
        }
        function onShowRequested() { win.show(); win.raise(); win.requestActivate(); }
        function onHideRequested() { win.hide(); }
    }
}
