// What Search.qml works out about its results, apart from finding them:
// which one is the top hit, how the kinds share the room there is, and the
// answer to a sum typed into the field.

.pragma library

// Takes from the longest kinds until no more than `room` results are left;
// what that leaves over goes to the first kinds that have more. `groups`:
// [{ entries: [] }], in the order shown.
function share(groups, room) {
    const longest = Math.max(0, ...groups.map(group => group.entries.length))
    const total = most => groups.reduce((sum, group) => sum + Math.min(group.entries.length, most), 0)
    let most = longest
    while (most > 1 && total(most) > room) {
        most--
    }
    let left = Math.max(0, room - total(most))
    return groups.map(group => {
        const more = group.entries.length > most && left > 0 ? 1 : 0
        left -= more
        return Object.assign({}, group, { entries: group.entries.slice(0, most + more) })
    })
}

function withoutExtension(name) {
    const dot = name.lastIndexOf(".")
    return dot > 0 ? name.substring(0, dot) : name
}

// The best of all: the first application; else the result with exactly the
// name typed; else the first whose name holds a word beginning with it. Null
// if there is none, or nothing to pick from.
function topHit(groups, wanted) {
    const all = groups.reduce((entries, group) => entries.concat(group.entries), [])
    if (all.length < 2) {
        return null
    }
    const applications = groups.find(group => group.kind === "applications")
    if (applications !== undefined && applications.entries.length > 0) {
        return applications.entries[0]
    }
    const text = wanted.toLowerCase()
    const named = all.find(entry => {
        const name = entry.name.toLowerCase()
        return name === text || withoutExtension(name) === text
    })
    return named ?? all.find(entry => (" " + entry.name.toLowerCase()).includes(" " + text)) ?? null
}

const constants = { pi: Math.PI, e: Math.E }
const functions = {
    sqrt: Math.sqrt, abs: Math.abs, exp: Math.exp, ln: Math.log, log: Math.log10, log2: Math.log2,
    sin: Math.sin, cos: Math.cos, tan: Math.tan, asin: Math.asin, acos: Math.acos, atan: Math.atan,
    sinh: Math.sinh, cosh: Math.cosh, tanh: Math.tanh, ceil: Math.ceil, floor: Math.floor, round: Math.round
}

// The value of a sum such as "2*(3+4)^2", as text with ten digits; empty if
// `text` is not one, or is only a number.
function calculate(text) {
    const parts = text.toLowerCase().replace(/[×⋅]/g, "*").replace(/÷/g, "/").replace(/−/g, "-")
        .match(/\d+\.?\d*(?:e[+-]?\d+)?|\.\d+(?:e[+-]?\d+)?|[a-z]+\d*|\*\*|[-+*\/^%!()]|\S/g) ?? []
    let place = 0
    let steps = 0
    const next = () => parts[place]
    const take = part => {
        if (parts[place] !== part) {
            return false
        }
        place++
        return true
    }
    const fail = () => { throw new Error("not a sum") }

    function value() {
        const part = parts[place++]
        if (part === undefined) {
            fail()
        }
        if (part === "(") {
            const inside = sum()
            return take(")") ? inside : fail()
        }
        if (/^[\d.]/.test(part)) {
            return Number(part)
        }
        if (Object.prototype.hasOwnProperty.call(constants, part)) {
            steps++
            return constants[part]
        }
        if (Object.prototype.hasOwnProperty.call(functions, part) && take("(")) {
            steps++
            const inside = sum()
            return take(")") ? functions[part](inside) : fail()
        }
        return fail()
    }
    function factorial() {
        let result = value()
        while (take("!")) {
            steps++
            if (result < 0 || result > 170 || result !== Math.floor(result)) {
                fail()
            }
            let product = 1
            for (let factor = 2; factor <= result; factor++) {
                product *= factor
            }
            result = product
        }
        return result
    }
    function signed() {
        if (take("-")) {
            return -signed()
        }
        return take("+") ? signed() : power()
    }
    // To the right first: 2^3^2 is 2^9; and before a sign: -2^2 is -4.
    function power() {
        const base = factorial()
        if (take("^") || take("**")) {
            steps++
            return Math.pow(base, signed())
        }
        return base
    }
    function product() {
        let result = signed()
        while (true) {
            if (take("*")) {
                result *= signed()
            } else if (take("/")) {
                result /= signed()
            } else if (take("%")) {
                result %= signed()
            } else {
                return result
            }
            steps++
        }
    }
    function sum() {
        let result = product()
        while (true) {
            if (take("+")) {
                result += product()
            } else if (take("-")) {
                result -= product()
            } else {
                return result
            }
            steps++
        }
    }

    try {
        const result = sum()
        if (next() !== undefined || steps === 0 || !Number.isFinite(result)) {
            return ""
        }
        return String(Number(result.toPrecision(10)))
    } catch (error) {
        return ""
    }
}
