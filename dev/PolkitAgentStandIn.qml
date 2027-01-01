// Stands in for Quickshell's PolkitAgent in dev/test-session, which has no
// polkit. `polkit-stand-in ask ACTION MESSAGE` over the shell's IPC begins a
// request; the password is "right".

import QtQuick
import Quickshell.Io

Item {
    id: agent

    readonly property bool isActive: flow !== null
    property var flow: null

    Component {
        id: request
        QtObject {
            id: one
            property string actionId
            property string message
            property string iconName: ""
            property var identities: [{ string: "tester", displayName: "Test Person" }, { string: "root", displayName: "" }]
            property var selectedIdentity: identities[0]
            property bool isResponseRequired: false
            property bool responseVisible: false
            property string supplementaryMessage: ""
            property bool supplementaryIsError: false
            signal authenticationFailed()

            function submit(password) {
                isResponseRequired = false
                checking.right = password === "right"
                checking.restart()
            }
            function cancelAuthenticationRequest() {
                agent.flow = null
            }
            onSelectedIdentityChanged: {
                isResponseRequired = false
                asking.restart()
            }
            property Timer asking: Timer {
                interval: 100
                running: true
                onTriggered: one.isResponseRequired = true
            }
            property Timer checking: Timer {
                property bool right: false
                interval: 600
                onTriggered: {
                    if (right) {
                        agent.flow = null
                        return
                    }
                    one.authenticationFailed()
                    one.asking.restart()
                }
            }
        }
    }

    IpcHandler {
        target: "polkit-stand-in"
        function ask(action: string, message: string): void {
            agent.flow = request.createObject(agent, { actionId: action, message: message })
        }
        function state(): string {
            return agent.flow === null ? "none" : agent.flow.selectedIdentity.string
        }
    }
}
