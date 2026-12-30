// What the search works out about its results (docs/re/RE_SPEC_Spotlight.md).
//
//   qmltestrunner -input tests/tst_search.qml

import QtQuick
import QtTest
import "../src/shell/SearchResults.js" as SearchResults

TestCase {
    name: "Search"

    function group(kind, names) {
        return { kind: kind, label: kind, entries: names.map(name => ({ name: name })) }
    }
    function counts(groups) {
        return groups.map(group => group.entries.length)
    }

    function test_theLongestKindsGiveWay() {
        const groups = [group("applications", ["a", "b"]), group("documents", Array(12).fill("d")),
                        group("folders", Array(7).fill("f"))]
        compare(counts(SearchResults.share(groups, 100)), [2, 12, 7])
        compare(counts(SearchResults.share(groups, 14)), [2, 6, 6])
        // One more for the first that has more.
        compare(counts(SearchResults.share(groups, 13)), [2, 6, 5])
        // Never none of a kind.
        compare(counts(SearchResults.share(groups, 1)), [1, 1, 1])
        compare(SearchResults.share([], 5), [])
    }

    function test_topHit() {
        const files = group("documents", ["My report.txt", "report.txt"])
        compare(SearchResults.topHit([files, group("applications", ["Reporter"])], "report").name, "Reporter")
        compare(SearchResults.topHit([files], "Report").name, "report.txt")
        compare(SearchResults.topHit([group("documents", ["unreported", "The reports"])], "report").name, "The reports")
        // One result is no choice.
        compare(SearchResults.topHit([group("documents", ["report"])], "report"), null)
    }

    function test_sums_data() {
        return [
            { tag: "order", sum: "2+3*4", answer: "14" },
            { tag: "brackets", sum: "(2 + 3) * 4", answer: "20" },
            { tag: "powers", sum: "-2^2+2^3^2", answer: "508" },
            { tag: "digits", sum: "1/3", answer: "0.3333333333" },
            { tag: "rounding", sum: "0.1+0.2", answer: "0.3" },
            { tag: "function", sum: "sqrt(16)+log2(8)", answer: "7" },
            { tag: "factorial", sum: "5!", answer: "120" },
            { tag: "constant", sum: "pi", answer: "3.141592654" },
            { tag: "signs", sum: "6 ÷ 2 × −1", answer: "-3" },
            { tag: "number", sum: "42", answer: "" },
            { tag: "word", sum: "report", answer: "" },
            { tag: "unfinished", sum: "2+", answer: "" },
            { tag: "nothing", sum: "", answer: "" },
            { tag: "by nought", sum: "1/0", answer: "" },
            { tag: "a date", sum: "constructor(1)", answer: "" }
        ]
    }
    function test_sums(row) {
        compare(SearchResults.calculate(row.sum), row.answer)
    }
}
