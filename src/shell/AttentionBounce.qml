// The hops of a dock icon whose program asks for attention, by the theme's
// [dock.attention_bounce]: rounds of `cycle_ms`, each with `hops` ([ms,
// share of the height]) and then rest. It asks for `first_ms`, then for
// `again_ms` in every `again_every_ms` until answered; a round begun is
// always finished. `lift` is how high the icon is, in pixels.

import QtQuick

Item {
    id: bounce

    // The theme's table; undefined for no hops.
    property var looks: undefined
    // The tile's size.
    property real size: 0
    property bool wanted: false

    property real lift: 0

    readonly property bool asks: wanted && looks !== undefined && !phase.resting

    onWantedChanged: {
        phase.stop()
        phase.resting = false
        phase.rounds = 0
        if (wanted && looks !== undefined) {
            phase.restart()
        }
    }
    onAsksChanged: {
        if (asks && !cycle.running) {
            cycle.start()
        }
    }

    // Asking and resting in turn.
    Timer {
        id: phase
        property bool resting: false
        property int rounds: 0
        interval: {
            if (bounce.looks === undefined) {
                return 0
            }
            if (resting) {
                return rounds === 1 ? bounce.looks.again_every_ms
                                    : bounce.looks.again_every_ms - bounce.looks.again_ms
            }
            return rounds === 0 ? bounce.looks.first_ms : bounce.looks.again_ms
        }
        onTriggered: {
            if (!resting) {
                rounds += 1
            }
            resting = !resting
            restart()
        }
    }

    property real time: 0
    NumberAnimation {
        id: cycle
        target: bounce
        property: "time"
        from: 0
        to: bounce.looks?.cycle_ms ?? 0
        duration: bounce.looks?.cycle_ms ?? 0
        onFinished: {
            bounce.lift = 0
            if (bounce.asks) {
                start()
            }
        }
    }
    onTimeChanged: lift = heightAt(time)

    // Each hop is a parabola.
    function heightAt(moment) {
        const full = looks.height[0] * size + looks.height[1]
        let start = 0
        for (const [duration, share] of looks.hops) {
            const along = (moment - start) / duration
            if (along >= 0 && along < 1) {
                return full * share * 4 * along * (1 - along)
            }
            start += duration
        }
        return 0
    }
}
