// What the authentication window says (src/shell/AuthenticationRequests.js).
// Run by: node test_authentication_requests.js PATH_TO_THE_FILE

const assert = require("assert")
const fs = require("fs")
const vm = require("vm")

const context = vm.createContext({})
vm.runInContext(fs.readFileSync(process.argv[2], "utf8").replace(".pragma library", ""), context)
const requests = [
    { command: ["pacman", "-S"], text: "%1 wants to install software.", button: "Install" },
    { action: "org.freedesktop.timedate1.", text: "%1 wants to set the clock." }
]
const words = { text: "%1 wants to make changes.", reason: "Type your password.", button: "OK" }

// A command's program counts without its folder, and all words have to fit.
assert.strictEqual(context.entryFor(requests, "x.exec", ["/usr/bin/pacman", "-S", "vim"]), requests[0])
assert.strictEqual(context.entryFor(requests, "x.exec", ["pacman"]), null)
assert.strictEqual(context.entryFor(requests, "org.freedesktop.timedate1.set-time", undefined), requests[1])
assert.strictEqual(context.entryFor(undefined, "x", []), null)

assert.strictEqual(context.wording(words, requests[0], "$& Store", "m").text, "$& Store wants to install software. Type your password.")
assert.strictEqual(context.wording(words, requests[0], "Store", "m").button, "Install")
assert.strictEqual(context.wording(words, null, "Finder", "m").text, "Finder wants to make changes. Type your password.")
// Nobody known asks: polkit's own sentence.
assert.strictEqual(context.wording(words, requests[0], "", "Mount the disk.").text, "Mount the disk. Type your password.")
assert.strictEqual(context.wording(words, requests[0], "", "m").button, "OK")
