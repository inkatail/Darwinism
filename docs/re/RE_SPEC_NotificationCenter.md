# Notification Center: 10.9.5 against the port

From `NotificationCenter.app` (x86_64, decompiled) and 2x screenshots of 10.9.
Points, not pixels. Everything is [VERIFIED] in the code unless marked.

## Status and gaps

Level 2 (see [PARITY.md](PARITY.md)). Not compared in Graphite.

- Without a choice in the settings, critical notifications and those that never run out are alerts.
- Nothing mirrors screens, so mirroring and presentation mode never turn Do Not Disturb on.
- The lock screen's banners can't be pressed, and don't wake a sleeping display.
- Buttons grow with their labels, as Linux programs name their own.
- No reply field, no Twitter, Facebook or Messages buttons.
- The close on starting the screen saver is not ported.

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
- "No New Notifications": Helvetica Bold 15 (`NCNotificationTableController.nib`), its middle on the middle of
  the table (constraint at `addSubview:` of `_noMessagesTF`), whose height includes the Do Not Disturb row
  scrolled out of sight; so half of that row above the middle of what is seen.
- **Status item** (`NCStatusButtonCell`): highlighted only while the button is down on it, and not with
  Option (`isHighlighted` @0x10000b66c); never for the open list. The blue is 30 wide, from 2
  left of the 27 wide picture (`drawInteriorWithFrame:inView:` @0x10000b34c). The list opens as the button goes down;
  let go after more than 0.5 s, it closes again (`statusItemClicked:` @0x10001a243).
- Five entries for each application [INFERRED from the preference's default].

## Banners and alerts

- 320 wide, 14 from the screen's edge. A banner stays 5 s; under the pointer it
  waits, and goes 2 s after the pointer left.
- One at a time. Another application's banner takes over with a fade of 0.25 s;
  the same application's waits about a second and then replaces the text.
- Arriving takes 0.7 s, ease in and out: turned 93° about the horizontal axis with
  its anchor 64 in front, perspective -1/1317, 15 lower. Leaving by itself or by a click:
  to the right, fading, 0.6 s. Closed or replaced: a fade of 0.25 s.
- An alert stays until answered. Buttons 56 × 23, font 11, 7 from the top and right, 5
  apart (`NCAlert.nib`, bezel style 11).
- A button with more to choose from (`-[NCAlertButton mouseDown:]` 0x10004ec26): held for
  0.25 s it opens a menu, a click is its first action. One that is only a menu opens it at
  once and shows `popdownArrow` while the pointer is over the alert (0x100029a66). The menu
  ends at the button's right edge (`_buildAndShowMenu` 0x10004f33c). In the port an alert's actions
  after the first are that menu; the hint `x-darwinism-action-menu` makes
  the button only a menu. Compared with a picture.
- With a sender's picture, the application's icon appears small, at 16.
- With Do Not Disturb on there is no banner and no sound.

- An open list doesn't hold banners back: `_centerOpen` only stops them from being swiped (`notificationWindowCanSwipe:left:` @0x10004698e) [VERIFIED].

## Do Not Disturb, order and the lock screen [VERIFIED unless noted, addresses in `NotificationCenter`]

- The row is there but out of view: on opening, the list is scrolled past it unless Do Not Disturb is on or `showDNDonNextOpen` is set (0x10003691f). The settings' sample picture posts `com.apple.notificationcenter.showdnd`; `_showDNDButton:` (0x100035aa7) then opens the list with the row in view. No code makes the row snap; in the port one notch of a mouse's wheel brings all of it, since a notch here is only 15 points.
- What decides (`reEvaluateDNDValueNow`, 0x10001060f), first match wins: no display, or locked or asleep with `dndOnDisplaySleep`; the user's switch; presentation mode; mirroring with `dndMirroring`; the hours.
- The switch (0x10004ffa5, 0x10004ff27) holds until midnight (`_significantTimeChange`, 0x10005027d) or until the hours change (`_prefsChanged:`, 0x10000992f), and turns the hours off as well as on. While mirroring it changes `dndMirroring` instead. It is kept with its date, so it survives a new login the same day.
- Under the switch: "Will turn off tomorrow", "Will turn off at %@", "Will turn off tomorrow at %@", "Enabled while mirrored".
- Order: `applicationOrder` while `sorts_manually` (0x100012a6e), which is the default. [INFERRED] By time, the newest first.
- One sound a second for each program at most (0x100027e99).
- Locked (`_addNotificationInLockscreen:display:animation:`, 0x10002f90e): the same window, so the same corner. One banner for each program; if its content is hidden or there are several, it says "1 new notification" or "%@ new notifications". [INFERRED] Then the program's name is the title.

In the port: `src/shell/NotificationPrograms.js`, `Banners.qml`, `NotificationColumn.qml`, `LockNotifications.qml`; tests in `tests/tst_notification_programs.qml`. The settings are in [Notifications pane](RE_SPEC_NotificationsPane.md).

## The slide [VERIFIED]

It is the Dock's: `DockNotificationCenter`, `_openNotificationCenterOnDisplay:` @0x100216257, `_closeNotificationCenter` @0x100216747, `_animateStart:duration:from:to:` @0x1002161a3, `_animationUpdateFrame` @0x100218278.

- 0.25 s both ways, along half a cosine wave. Started half way, it takes only the rest of that time.
- Every window below the Dock's level (`kCGDockWindowLevelKey`) moves aside by the list's width (`_gatherWindowsToTransformAndClip:` @0x1002172b5); the menu bar and the Dock are at or above it and stay.
- All of them in one update of the screen: `CGSDisableUpdateToken`, `CGSSetWindowTransformsAtPlacement`, `CGSReenableUpdateToken`. The list itself does not move and draws nothing in step; there is only ever one edge. (In the port the compositor keeps the list under the desktop for that: `desktop-aside/keep-under`. Before, the shell uncovered the list by a clock of its own, two to three frames late, and two edges were seen.)
- The edge is a window one level above the desktop picture that moves along (`_setupShadowWindow` @0x1000228ec): a line of white 10 % times the progress, then black from 38 % to nothing over 9 points. (The port's line does not fade.)
- A Dock that is in the way fades out with it.
