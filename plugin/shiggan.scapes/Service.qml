import QtQuick
import Quickshell.Io

Item {
    // Only manage our own child. A manually launched Scapes instance keeps
    // ownership of its socket and survives unloading this service.
    Process {
        id: wallpaper
        command: ["scapes"]
        running: true
        Component.onDestruction: if (running) running = false
    }
}
