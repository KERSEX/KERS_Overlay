// Zielflagge: kleines Schachbrett-Faehnchen (Tower-Zeilen, F1-TV-Rundenleiste).

import QtQuick

Item {
    width: 22
    height: 15

    Rectangle {
        anchors.fill: parent
        color: "#f4f4f6"
        radius: 2
        border.width: 1
        border.color: Qt.rgba(0, 0, 0, 0.65)
        clip: true
        // Echtes Schachbrett aus 3,75-px-Feldern, wie die beiden 45deg-Verlaeufe
        // in .finish-flag.
        Grid {
            columns: 6
            rows: 4
            Repeater {
                model: 24
                Rectangle {
                    required property int index
                    width: 3.75
                    height: 3.75
                    color: ((index % 6) + Math.floor(index / 6)) % 2 === 0 ? "#14141a" : "transparent"
                }
            }
        }
    }
}
