// What the authentication window says for a request, from the config's
// [authentication] `requests`.

.pragma library

// Whether `command` begins with the words of `wanted`, its program without
// its folder.
function startsWith(command, wanted) {
    return wanted.length > 0 && wanted.length <= command.length && wanted.every((word, index) =>
        (index === 0 ? String(command[0]).split("/").pop() : String(command[index])) === word)
}

// The entry for an action and, for pkexec, the command it is to run; the
// first that fits, or null.
function entryFor(requests, actionId, command) {
    return (requests ?? []).find(one => one.command !== undefined
        ? startsWith(command ?? [], one.command)
        : one.action !== undefined && actionId.startsWith(one.action)) ?? null
}

// The window's sentence and its button. Who asks is named only when it is
// known; otherwise polkit's own message says what is asked for.
function wording(words, entry, program, message) {
    const sentence = program === ""
        ? message
        : (entry?.text ?? words.text ?? "%1 wants to make changes.").replace("%1", () => program)
    return {
        text: [sentence, words.reason ?? "Type your password to allow this."].filter(part => part !== "").join(" "),
        button: (program === "" ? undefined : entry?.button) ?? words.button ?? "OK"
    }
}
