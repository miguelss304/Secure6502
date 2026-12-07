import QtQuick

// Diagrama de bloques de Secure6502: CPU -> MPU/Bus seguro -> Memoria.
// El objeto "emulator" (EmulatorController) lo inyecta la ventana principal.
Rectangle {
    id: root
    color: "#1b1b22"
    implicitWidth: 560
    implicitHeight: 250

    readonly property string mode: emulator.privilegeMode
    readonly property bool secure: emulator.securityEnabled
    readonly property color modeColor: mode === "USER" ? "#1e88e5"
                                       : (mode === "SUPERVISOR" ? "#fb8c00" : "#757575")

    readonly property real bw: Math.min(150, width * 0.24)
    readonly property real bh: Math.min(110, height * 0.46)
    readonly property real cy: height * 0.40

    property real pulse: 1.0        // Latido del anillo mientras la CPU ejecuta
    property real flash: 0.0        // 0..1: intensidad del bloqueo de la MPU
    property int lastViolations: 0
    property int lastPc: -1

    SequentialAnimation on pulse {
        running: emulator.running
        loops: Animation.Infinite
        NumberAnimation { to: 0.45; duration: 500 }
        NumberAnimation { to: 1.0; duration: 500 }
    }

    component Block: Rectangle {
        property string title
        property string subtitle
        property color accent: "#9e9e9e"

        radius: 10
        color: "#2b2b33"
        border.width: 3
        border.color: accent
        Behavior on border.color { ColorAnimation { duration: 250 } }

        Text {
            id: titleText
            anchors.horizontalCenter: parent.horizontalCenter
            y: parent.height * 0.22
            text: parent.title
            color: "white"
            font.bold: true
            font.pixelSize: 16
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            y: titleText.y + 28
            width: parent.width - 14
            text: parent.subtitle
            color: "#b0b0b8"
            font.pixelSize: 11
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
        }
    }

    // Anillo de privilegio alrededor de la CPU
    Rectangle {
        x: cpu.x - 8
        y: cpu.y - 8
        width: cpu.width + 16
        height: cpu.height + 16
        radius: 18
        color: "transparent"
        border.width: 4
        border.color: root.modeColor
        opacity: emulator.running ? root.pulse : 1.0
        Behavior on border.color { ColorAnimation { duration: 300 } }
    }

    Block {
        id: cpu
        x: root.width * 0.05 + 8
        y: root.cy - height / 2
        width: root.bw
        height: root.bh
        title: "CPU 6502"
        subtitle: root.mode === "CLASSIC" ? "Sin modos de privilegio" : "Modo " + root.mode
        accent: root.modeColor
    }

    Block {
        id: bus
        x: (root.width - width) / 2
        y: root.cy - height / 2
        width: root.bw
        height: root.bh
        title: root.secure ? "MPU + Bus seguro" : "Bus (sin MPU)"
        subtitle: root.secure ? "Permisos R/W/X por página" : "Protección desactivada"
        accent: root.flash > 0.01 ? "#e53935" : (root.secure ? "#43a047" : "#616161")
        opacity: root.secure ? 1.0 : 0.5
    }

    Block {
        id: mem
        x: root.width * 0.95 - width - 8
        y: root.cy - height / 2
        width: root.bw
        height: root.bh
        title: "Memoria 64 KB"
        subtitle: "256 páginas de 256 bytes"
        accent: "#8e8e9a"
    }

    // Conexiones
    Rectangle {
        x: cpu.x + cpu.width + 8
        y: root.cy - 1.5
        width: bus.x - x - 8
        height: 3
        color: "#5a5a6a"
    }
    Rectangle {
        x: bus.x + bus.width + 8
        y: root.cy - 1.5
        width: mem.x - x - 8
        height: 3
        color: "#5a5a6a"
    }

    // Paquete de datos que viaja de la CPU a la memoria
    Rectangle {
        id: dot
        width: 12
        height: 12
        radius: 6
        y: root.cy - 6
        x: 0
        visible: false
        color: root.flash > 0.01 ? "#e53935" : root.modeColor
    }

    SequentialAnimation {
        id: travel
        ScriptAction { script: { dot.visible = true; dot.x = cpu.x + cpu.width } }
        NumberAnimation { target: dot; property: "x"; to: mem.x - 12; duration: 260 }
        ScriptAction { script: dot.visible = false }
    }

    SequentialAnimation {
        id: blockedAnim
        ScriptAction { script: { dot.visible = true; dot.x = cpu.x + cpu.width } }
        NumberAnimation { target: dot; property: "x"; to: bus.x - 14; duration: 160 }
        NumberAnimation { target: root; property: "flash"; to: 1.0; duration: 100 }
        PauseAnimation { duration: 1800 }
        ScriptAction { script: dot.visible = false }
        NumberAnimation { target: root; property: "flash"; to: 0.0; duration: 400 }
    }

    // Mensaje de bloqueo bajo la MPU
    Text {
        id: blockedText
        anchors.horizontalCenter: bus.horizontalCenter
        y: bus.y + bus.height + 16
        text: "ACCESO BLOQUEADO"
        color: "#ff5252"
        font.bold: true
        font.pixelSize: 15
        opacity: root.flash
    }
    Text {
        anchors.horizontalCenter: bus.horizontalCenter
        y: blockedText.y + 22
        text: emulator.lastViolationText
        color: "#ff8a80"
        font.pixelSize: 12
        opacity: root.flash
    }

    // Línea de estado
    Text {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: 10
        color: "#9a9aa8"
        font.pixelSize: 12
        text: "Modo: " + (root.mode === "CLASSIC" ? "6502 clásico" : root.mode)
              + "   |   Violaciones: " + emulator.violationCount
    }

    Connections {
        target: emulator
        function onStateUpdated() {
            var count = emulator.violationCount
            if (count < root.lastViolations) {          // El escenario se reinició
                blockedAnim.stop()
                travel.stop()
                dot.visible = false
                root.flash = 0.0
            } else if (count > root.lastViolations) {   // Nueva violación: la MPU bloquea el acceso
                travel.stop()
                blockedAnim.restart()
            } else if (emulator.pc !== root.lastPc && !blockedAnim.running) {
                travel.restart()                        // Actividad normal del bus
            }
            root.lastViolations = count
            root.lastPc = emulator.pc
        }
    }
}
