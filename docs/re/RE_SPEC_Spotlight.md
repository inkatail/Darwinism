# Spotlight's menu: 10.9.5 against the port

From `Search.bundle` (x86_64, decompiled; class and method names are its own) and
2x screenshots of 10.9. Points, not pixels. Everything is [VERIFIED] in the code
unless marked. Databases and decompiled output stay outside git.

## Status and gaps

Level 2 (see [PARITY.md](PARITY.md)). Not compared in Graphite.

- No Look Up (Command-L, -D), as there is no dictionary, nor help and menu actions.
- Contents come from Baloo's index if it is on, else from small text files read
  on the spot. No messages, contacts or events, and no indexing dot.
- The preview has pictures, thumbnails other programs made, the start of a text, or
  the icon with name, size and date. It isn't Quick Look: nothing plays or scrolls.
  Its size and shade are [INFERRED].
- The web search opens the address in the config, not a system-wide choice.

## Layout

- The box is 430 wide, its strip 31 high. The heading column is
  `max(104, widest heading) + 8 + 8`, which is 120 in English. Icons start 9 after it,
  names 33 after it (at most 257 wide, 20 short of the edge). The field is
  295 wide and starts 9 after the column.
- Fonts: system 12 for names, system 11 (#8c8c8c) for headings, bold 12 white with
  a shadow (one up, blur 1, black at 0.3) for the label. Long names lose their end.
- Rows of one kind are 21 apart, a new kind 29. Text-only lines (Show All,
  Preferences) have a mark about 16 high, results one of 20, both of full width.
- Height: at most 0.9 of `min(screen's visible height, 1050)`. What doesn't fit is
  taken evenly from the longest kinds; a kind has at most 40.

## Order

Show All in Finder, Top Hit, help and menu actions, Calculator, the kinds, Look Up,
Web Searches, Spotlight Preferences. The kinds, until the user reorders them
(`orderedItems`): Applications, System Preferences, Documents, Folders,
Presentations, Spreadsheets, PDF Documents, messages, Contacts, events, Images,
Webpages, Music, Movies, Fonts, Source, Other. Source goes under Other without the
developer tools. There is no line for an empty result, and Show All appears only
with results.

The top hit exists only with more than one result: the first application, else
the first exact name, else the first whose name matches. It is marked at first.

## Behaviour

- The box is there at once and fades out in 0.16 s. A chosen line blinks 50 ms off,
  50 ms on.
- The text stays for 480 s after closing. Escape empties the field, then closes.
- The spinner appears after 0.15 s; results refresh every 0.5 s.
- Return opens; Command-Return, Command-R and Command-click show the file in Finder.
  Command-T goes to the top hit, Command-Up/Down to the next kind, Command-B searches the
  web, Command-comma opens the preferences.
- The status item is 36 wide.

**Preview** (`-[MDMenuView showBubbleForIndex:]` @0x1b485): 0.5 s after a result is
marked, on the box's left (`setPreferredEdge: 0`); at once while one is showing and the
mark stays within the same kind. Applications, preference panes and sums have none
(`-[MDNode _isBubbleWorthyIfSnippetShown:]` @0xadb0).
