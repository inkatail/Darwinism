// Status item: Bluetooth. Its menu switches Bluetooth, lists known devices
// (a click connects or disconnects one), and while open, looks for devices
// nearby and pairs the one chosen; the shell's BluetoothPairing asks for a
// PIN or code if the device needs one.

import QtQuick
import Quickshell
import Quickshell.Bluetooth
import Quickshell.Io
import ".."

StatusItem {
    id: item

    readonly property var adapter: Bluetooth.defaultAdapter
    readonly property bool on: adapter !== null && adapter.enabled
    readonly property var allDevices: adapter !== null ? adapter.devices.values : []

    // Nameless devices are reported under their address; they mean nothing to
    // a person.
    function hasName(device) {
        return device.name !== "" && device.name.replace(/-/g, ":") !== device.address
    }
    readonly property var devices: allDevices.filter(device => device.paired || device.connected)
        .sort((one, other) => (other.connected - one.connected) || one.name.localeCompare(other.name))
    readonly property bool anyConnected: devices.some(device => device.connected)
    readonly property var nearby: allDevices.filter(device => !device.paired && !device.connected && hasName(device))

    shown: adapter !== null
    // A theme may have a picture of its own for a connection.
    iconName: !on ? "bluetooth-disabled"
        : (anyConnected && (statusLooks.icons ?? ({}))["bluetooth-connected"] !== undefined
           ? "bluetooth-connected" : "bluetooth-active")

    // Wording: [status.bluetooth].
    readonly property var words: (panel.settings.config.status ?? ({})).bluetooth ?? ({})

    // Discovery runs only while the menu is open, since it costs power and
    // keeps the adapter busy; discovery started by someone else is left alone.
    property bool startedLooking: false
    onOpenChanged: {
        if (adapter === null) {
            return
        }
        if (open && on && showsNearby && !adapter.discovering) {
            adapter.discovering = true
            startedLooking = true
        } else if (!open && startedLooking) {
            adapter.discovering = false
            startedLooking = false
        }
    }

    // Once paired, the chosen device is trusted (so it may reconnect by
    // itself) and connected.
    property var pairingDevice: null
    Connections {
        target: item.pairingDevice
        function onPairedChanged() {
            const device = item.pairingDevice
            if (device !== null && device.paired) {
                device.trusted = true
                device.connect()
                item.pairingDevice = null
            }
        }
        // Pairing ended without a pairing: turned down, or timed out.
        function onPairingChanged() {
            const device = item.pairingDevice
            if (device !== null && !device.pairing && !device.paired) {
                item.pairingDevice = null
            }
        }
    }

    // Entry ids: fixed ones, and per-device ones counted from a base.
    readonly property int switchId: 1
    readonly property int settingsId: 2
    readonly property int deviceBaseId: 1000
    readonly property int nearbyBaseId: 3000
    readonly property int preferencesBaseId: 5000

    // Whether unpaired devices are looked for and listed, and whether a
    // device's entry holds a submenu instead of being ticked.
    readonly property bool showsNearby: words.show_nearby ?? true
    readonly property bool deviceMenus: words.device_menus ?? false

    // What a device's submenu offers, by the kind of its icon.
    function preferencesOf(device) {
        const kinds = words.device_settings ?? []
        return kinds.findIndex(kind => device.icon.indexOf(kind.icon) >= 0)
    }
    // Sending files is another program's work; offered if it is installed.
    readonly property int sendId: 3
    property bool canSendFiles: false
    Process {
        running: (item.words.send_file_command ?? []).length > 0
        command: ["sh", "-c", 'command -v "$1"', "sh", (item.words.send_file_command ?? [""])[0]]
        onExited: code => item.canSendFiles = code === 0
    }

    function menuOf(device, index) {
        const items = [entry(deviceBaseId + index, device.connected ? (words.disconnect_label ?? "Disconnect")
                                                                    : (words.connect_label ?? "Connect"), true)]
        const kind = preferencesOf(device)
        if (kind >= 0) {
            items.push(separator)
            items.push(entry(preferencesBaseId + kind, words.device_settings[kind].label, true))
        }
        return items
    }

    function entry(id, label, enabled, children) {
        return { id: id, label: label, enabled: enabled, separator: false,
                 checkable: false, checked: false, shortcut: [], children: children ?? [] }
    }
    readonly property var separator: ({ id: 0, label: "", enabled: false, separator: true,
                                        checkable: false, checked: false, shortcut: [], children: [] })

    menuItems: {
        const items = [
            entry(0, on ? (words.on_label ?? "Bluetooth is on") : (words.off_label ?? "Bluetooth is off"), false),
            entry(switchId, on ? (words.turn_off_label ?? "Turn off") : (words.turn_on_label ?? "Turn on"), true)
        ]
        if (on) {
            if (devices.length > 0) {
                items.push(separator)
                items.push(entry(0, words.devices_label ?? "Devices", false))
                // One entry each: ticked while connected, a click connects or
                // disconnects it; the charge, if known, after the name.
                for (let index = 0; index < devices.length; index++) {
                    const device = devices[index]
                    let label = device.name
                    if (device.batteryAvailable) {
                        label += "  " + (words.battery_label ?? "Battery: %1%").replace("%1", Math.round(device.battery * 100))
                    }
                    if (deviceMenus) {
                        const parent = entry(0, device.name, true, menuOf(device, index))
                        parent.bold = device.connected
                        if (device.batteryAvailable && device.battery <= (words.low_battery ?? 0.1)) {
                            parent.label += "  " + (words.low_battery_label ?? "— low battery")
                        }
                        items.push(parent)
                        continue
                    }
                    const deviceEntry = entry(deviceBaseId + index, label, true)
                    deviceEntry.checkable = true
                    deviceEntry.checked = device.connected
                    items.push(deviceEntry)
                }
            }

            if (showsNearby) {
                items.push(separator)
                items.push(entry(0, words.nearby_label ?? "Nearby", false))
            }
            if (showsNearby && nearby.length === 0) {
                items.push(entry(0, words.searching_label ?? "Searching…", false))
            }
            for (let index = 0; showsNearby && index < nearby.length; index++) {
                const pairing = nearby[index] === pairingDevice || nearby[index].pairing
                items.push(entry(nearbyBaseId + index,
                                 pairing ? (words.pairing_label ?? "%1 (pairing…)").replace("%1", nearby[index].name)
                                         : nearby[index].name,
                                 !pairing))
            }
        }
        if (on && canSendFiles) {
            items.push(separator)
            items.push(entry(sendId, words.send_file_label ?? "Send File…", true))
        }
        if ((words.settings_command ?? []).length > 0) {
            items.push(separator)
            items.push(entry(settingsId, words.settings_label ?? "Bluetooth Settings…", true))
        }
        return items
    }

    onChosen: id => {
        if (adapter === null) {
            return
        }
        if (id === sendId) {
            Quickshell.execDetached(words.send_file_command)
            return
        }
        if (id === switchId) {
            adapter.enabled = !adapter.enabled
        } else if (id === settingsId) {
            Quickshell.execDetached(words.settings_command)
        } else if (id >= preferencesBaseId) {
            Quickshell.execDetached(words.device_settings[id - preferencesBaseId].command)
        } else if (id >= nearbyBaseId) {
            const device = nearby[id - nearbyBaseId]
            if (device !== undefined) {
                pairingDevice = device
                device.pair()
            }
        } else if (id >= deviceBaseId) {
            const device = devices[id - deviceBaseId]
            if (device === undefined) {
                return
            }
            if (device.connected) {
                device.disconnect()
            } else {
                device.connect()
            }
        }
    }
}
