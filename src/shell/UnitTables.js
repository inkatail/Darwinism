// The units the Unit Converter knows: each as what one of it is in its
// category's base unit, and for temperatures what is added to it before that.
.pragma library

const categories = [
    { name: "Area", from: 0, to: 4, digits: 8, units: [
        ["Square Mile", 2589988.110336], ["Square Yard", 0.83612736], ["Square Foot", 0.09290304],
        ["Square Inch", 0.00064516], ["Hectare", 1e4], ["Acre", 4046.8564224], ["Square Kilometer", 1e6],
        ["Square Meter", 1], ["Square Centimeter", 1e-4], ["Square Millimeter", 1e-6]] },
    { name: "Currency", from: 0, to: 0, digits: 8, units: [] },
    { name: "Energy", from: 3, to: 0, digits: 8, units: [
        ["Btus", 1055.05585262], ["Calories", 4.1868], ["Ergs", 1e-7], ["Foot-Pounds", 1.3558179483314004],
        ["Joules", 1], ["Kilogram-Calories", 4186.8], ["Kilogram-Meters", 9.80665],
        ["Kilowatt-Hours", 3.6e6], ["Newton-Meters", 1], ["Watt-Hours", 3600]] },
    { name: "Length", from: 1, to: 5, digits: 8, units: [
        ["Mile (nautical)", 1852], ["Mile", 1609.344], ["Yard", 0.9144], ["Foot", 0.3048], ["Inch", 0.0254],
        ["Kilometer", 1000], ["Meter", 1], ["Centimeter", 0.01], ["Millimeter", 0.001]] },
    { name: "Power", from: 4, to: 0, digits: 8, units: [
        ["Btus/Minute", 17.584264210333333], ["Foot-Pounds/Minute", 0.022596965805523333],
        ["Foot-Pounds/Second", 1.3558179483314004], ["Horsepower", 745.6998715822702],
        ["Kilowatts", 1000], ["Watts", 1]] },
    { name: "Pressure", from: 0, to: 6, digits: 8, units: [
        ["Pounds/Square Foot", 47.88025898033584], ["Pounds/Square Inch", 6894.757293168361],
        ["Atmospheres", 101325], ["Bars", 1e5], ["Inches of Mercury", 3386.388640341],
        ["Centimeters of Mercury", 1333.22387415], ["Kilograms/Square Meter", 9.80665], ["Pascals", 1]] },
    { name: "Speed", from: 1, to: 5, digits: 8, units: [
        ["Knots", 1852 / 3600], ["Miles/Hour", 0.44704], ["Miles/Minute", 26.8224], ["Feet/Minute", 0.00508],
        ["Feet/Second", 0.3048], ["Kilometers/Hour", 1 / 3.6], ["Kilometers/Minute", 1000 / 60],
        ["Meters/Second", 1]] },
    { name: "Temperature", from: 0, to: 1, digits: 5, units: [
        ["Celsius", 1, 0], ["Fahrenheit", 5 / 9, -32], ["Kelvin", 1, -273.15]] },
    { name: "Time", from: 3, to: 4, digits: 8, units: [
        ["Years", 31557600], ["Weeks", 604800], ["Days", 86400], ["Hours", 3600], ["Minutes", 60],
        ["Seconds", 1], ["Milliseconds", 1e-3], ["Microseconds", 1e-6], ["Nanoseconds", 1e-9]] },
    { name: "Volume", from: 2, to: 8, digits: 8, units: [
        ["Cubic Feet", 28.316846592], ["Gallon (Imperial)", 4.54609], ["Gallon (US)", 3.785411784],
        ["Quart (US)", 0.946352946], ["Pint (US)", 0.473176473], ["Fluid Ounce (US)", 0.0295735295625],
        ["Cup", 0.2365882365], ["Tablespoon", 0.01478676478125], ["Teaspoon", 0.00492892159375],
        ["Dram (US)", 0.0036966911953125], ["Cubic Meter", 1000], ["Liter", 1]] },
    { name: "Weight", from: 1, to: 5, digits: 8, units: [
        ["Short Ton (US)", 907.18474], ["Pound (US)", 0.45359237], ["Ounce (US)", 0.028349523125],
        ["Stone", 6.35029318], ["Long Ton (UK)", 1016.0469088], ["Metric Ton", 1000], ["Kilogram", 1],
        ["Gram", 0.001]] }
]

function convert(amount, from, to) {
    return (amount + (from[2] ?? 0)) * from[1] / to[1] - (to[2] ?? 0)
}

// At most `digits` places after the point, none of them a needless zero;
// what is then nothing is written with an exponent.
function written(value, digits, point) {
    let text = value.toFixed(digits)
    if (Math.abs(value) >= 1e13 || (value !== 0 && Number(text) === 0)) {
        text = value.toPrecision(6).replace(/\.?0+(e|$)/, "$1")
    } else if (digits > 0) {
        text = text.replace(/\.?0+$/, "")
    }
    if (text === "-0") {
        text = "0"
    }
    return text.replace(".", point)
}

// What someone typed, as a number; NaN if it is none.
function read(text, point) {
    const plain = text.trim().replace(point, ".")
    return /^[-+]?(\d+\.?\d*|\.\d+)(e[-+]?\d+)?$/i.test(plain) ? Number(plain) : NaN
}
