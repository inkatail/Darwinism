# Notification Center: 10.9.5 against the port

From `NotificationCenter.app` (x86_64, decompiled) and 2x screenshots of 10.9.
Points, not pixels. Everything is [VERIFIED] in the code unless marked.

## The list

- 300 wide, from under the menu bar. Closes on a click outside, on Escape, when
  a notification is opened and when the screens change. Up and Down mark an entry,
  Return opens it.
- **Do Not Disturb** is a row 60 high above the first section, scrolled out of
  sight on opening unless it is on. Title Helvetica Bold 13; the switch is 64 × 21, 22
  down and 10 from the edge; "Will turn off tomorrow" in Helvetica 11 while on.
  It ends at midnight. Option-click on the status item turns it on and off, and its
  icon is then grey.
- **Section heading**: 24 high; icon of 16 at 10, name Helvetica Bold 14 at 32, close button 7
  from the edge. It stays at the top while its entries scroll under it, then with
  the plain colour rgb(0.1757, 0.1778, 0.1988).
- **Entry**: blue dot in a 17 × 17 box at 9, in the middle; title Helvetica Bold 13
  at 32; text Helvetica 13, at most three lines of 17; time Helvetica Bold 11, 12 from
  the edge. A picture is at most 64, in a white frame of 2. All text has a black
  shadow, one down, blur 1.5.
- The settings button is 8 from the corner; the room kept under the list is
  `max(40, dock + bar)`.
- Times: "now", "%m ago", the time, "Yesterday, time", "%@ days ago", the short
  date; renewed each minute.
- Five entries for each application [INFERRED from the preference's default].

## Banners and alerts

- 320 wide, 14 from the screen's edge. A banner stays 5 s; under the pointer it
  waits, and goes 2 s after the pointer left.
- One at a time. Another application's banner takes over with a fade of 0.25 s;
  the same application's waits about a second and then replaces the text.
- Arriving takes 0.7 s, ease in and out: turned 93° about the horizontal axis with
  its anchor 64 in front, perspective -1/1317, 15 lower. Leaving by itself or by a click:
  to the right, fading, 0.6 s. Closed or replaced: a fade of 0.25 s.
- An alert stays until answered. Buttons 56 × 22, font 11, 8 from the top and right, 6
  apart.
- With a sender's picture, the application's icon appears small, at 16.
- With Do Not Disturb on there is no banner and no sound.

## Where the port still differs

- Which programs send alerts is the sender's urgency, not a choice per program.
- Buttons grow with their labels, as Linux programs name their own.
- No reply field, no Twitter, Facebook or Messages buttons, no manual order.
- The close on starting the screen saver is not ported.

## The slide [VERIFIED]

It is the Dock's: `DockNotificationCenter`, `_openNotificationCenterOnDisplay:` @0x100216257, `_closeNotificationCenter` @0x100216747, `_animateStart:duration:from:to:` @0x1002161a3, `_animationUpdateFrame` @0x100218278.

- 0.25 s both ways, along half a cosine wave. Started half way, it takes only the rest of that time.
- Every window below the Dock's level (`kCGDockWindowLevelKey`) moves aside by the list's width (`_gatherWindowsToTransformAndClip:` @0x1002172b5); the menu bar and the Dock are at or above it and stay.
- All of them in one update of the screen: `CGSDisableUpdateToken`, `CGSSetWindowTransformsAtPlacement`, `CGSReenableUpdateToken`. The list itself does not move and draws nothing in step; there is only ever one edge. (In the port the compositor keeps the list under the desktop for that: `desktop-aside/keep-under`. Before, the shell uncovered the list by a clock of its own, two to three frames late, and two edges were seen.)
- The edge is a window one level above the desktop picture that moves along (`_setupShadowWindow` @0x1000228ec): a line of white 10 % times the progress, then black from 38 % to nothing over 9 points. (The port's line does not fade.)
- A Dock that is in the way fades out with it.
