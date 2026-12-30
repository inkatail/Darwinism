// Reads contact cards (vCard 2.1 to 4.0) for the Contacts widget.
.pragma library

function unescaped(text) {
    return text.replace(/\\([\\,;nN])/g, (_, sign) => sign === "n" || sign === "N" ? "\n" : sign)
}

// Splits at `sign` where no backslash precedes it.
function parts(text, sign) {
    const found = [""]
    for (let i = 0; i < text.length; i++) {
        if (text[i] === sign) {
            found.push("")
        } else {
            found[found.length - 1] += text[i] === "\\" ? text[i] + (text[++i] ?? "") : text[i]
        }
    }
    return found.map(unescaped)
}

function quotedPrintable(text) {
    try {
        return decodeURIComponent(text.replace(/%/g, "%25").replace(/=([0-9A-F]{2})/gi, "%$1"))
    } catch (e) {
        return text
    }
}

function label(parameters, fallback) {
    const known = { CELL: "mobile", MOBILE: "mobile", HOME: "home", WORK: "work", FAX: "fax", MAIN: "main", OTHER: "other", IPHONE: "iPhone" }
    for (const parameter of parameters) {
        for (const value of parameter.toUpperCase().replace(/^TYPE=/, "").replace(/"/g, "").split(",")) {
            if (known[value]) {
                return known[value]
            }
        }
    }
    return fallback
}

// [{ name, company, sort, isCompany, photo, lines: [{ label, value, link }] }],
// by last name.
function read(text) {
    const cards = []
    // A line that begins with a space goes on; so does one of quoted-printable
    // that ends with "=".
    const lines = text.replace(/\r\n?/g, "\n").replace(/\n[ \t]/g, "").replace(/=\n(?=[^\n]*)/g, (match, at, all) =>
        /QUOTED-PRINTABLE/i.test(all.slice(all.lastIndexOf("\n", at - 1) + 1, at)) ? "" : match).split("\n")
    let card = null
    for (const line of lines) {
        const colon = line.search(/:(?=(?:[^"]*"[^"]*")*[^"]*$)/)
        if (colon < 0) {
            continue
        }
        const [field, ...parameters] = line.slice(0, colon).split(";")
        const name = field.replace(/^.*\./, "").toUpperCase()
        let value = line.slice(colon + 1).trim()
        if (parameters.some(one => /QUOTED-PRINTABLE/i.test(one))) {
            value = quotedPrintable(value)
        }
        if (name === "BEGIN") {
            card = { name: "", company: "", sort: "", isCompany: false, photo: "", lines: [] }
            continue
        }
        if (card === null) {
            continue
        }
        if (name === "END") {
            card.isCompany = card.isCompany || card.name === ""
            card.name = card.name || card.company
            card.sort = (card.sort || card.name).toLowerCase()
            if (card.name !== "") {
                cards.push(card)
            }
            card = null
        } else if (value === "") {
            continue
        } else if (name === "FN") {
            card.name = unescaped(value)
        } else if (name === "N") {
            const [last, first] = parts(value, ";")
            card.sort = (last + " " + (first ?? "")).trim()
            card.name = card.name || ((first ?? "") + " " + last).trim()
        } else if (name === "ORG") {
            card.company = parts(value, ";").filter(part => part !== "").join(", ")
        } else if (name === "X-ABSHOWAS") {
            card.isCompany = value.toUpperCase() === "COMPANY"
        } else if (name === "TEL") {
            const plain = value.replace(/^tel:/i, "")
            card.lines.push({ label: label(parameters, "phone"), value: plain, link: "tel:" + plain.replace(/[^+\d]/g, "") })
        } else if (name === "EMAIL") {
            card.lines.push({ label: label(parameters, "email"), value: value, link: "mailto:" + value })
        } else if (name === "URL") {
            const address = unescaped(value)
            card.lines.push({ label: "home page", value: address, link: /^https?:/.test(address) ? address : "https://" + address })
        } else if (name === "ADR") {
            const place = parts(value, ";").slice(2).filter(part => part !== "")
            if (place.length > 0) {
                card.lines.push({ label: label(parameters, "address"), value: place.join("\n"),
                                  link: "https://www.openstreetmap.org/search?query=" + encodeURIComponent(place.join(", ").replace(/\n/g, ", ")) })
            }
        } else if (name === "BDAY") {
            const day = value.match(/^(\d{4})-?(\d\d)-?(\d\d)/)
            card.lines.push({ label: "birthday", value: day ? day[1] + "-" + day[2] + "-" + day[3] : value, link: "" })
        } else if (name === "NOTE") {
            card.lines.push({ label: "note", value: unescaped(value), link: "" })
        } else if (name === "PHOTO") {
            const encoded = parameters.some(one => /BASE64|ENCODING=B$/i.test(one))
            if (encoded) {
                const kind = parameters.some(one => /PNG/i.test(one)) ? "png" : "jpeg"
                card.photo = "data:image/" + kind + ";base64," + value.replace(/\s/g, "")
            } else if (/^data:image\/(png|jpe?g);base64,/.test(value)) {
                card.photo = value
            }
        }
    }
    return cards.sort((one, other) => one.sort.localeCompare(other.sort))
}

// The cards whose words begin with all of what was typed.
function matching(cards, typed) {
    const wanted = typed.toLowerCase().split(/\s+/).filter(word => word !== "")
    return wanted.length === 0 ? [] : cards.filter(card => {
        const words = (card.name + " " + card.company).toLowerCase().split(/[\s,]+/)
        return wanted.every(part => words.some(word => word.startsWith(part)))
    })
}
