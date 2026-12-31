# RE_SPEC_NotificationsPane — System Preferences > Notifications, OS X 10.9.5

Labels as in `AGENTS.md` §4. The list, the banners and Do Not Disturb itself are in [Notification Center](RE_SPEC_NotificationCenter.md).

## Status and gaps

Level 2 (see [PARITY.md](PARITY.md)). Compared in Aqua at 2x. Without effect: Help, mirroring, FaceTime. Not looked at: Graphite, dark, 1x. The table is §7.

## 1. Artifact

`Essentials.pkg`: `System/Library/PreferencePanes/Notifications.prefPane`, version 1.0 (222.6, build 13D15), x86_64 only. SHA-256 of `Contents/MacOS/Notifications`: `2894fe046fb3a7cfef6f3d1c17957fc9276232218354d300c0b6e8bbf851e91c`. Principal class `NotificationCenterPref`, main nib `NotificationCenterPref`. Workspace: `/mnt/ziom2/re-workspace/notifications-rea/` (outside git). Addresses below are in that file.

Reference: `10-9-Mavericks-System-Preferences-Notifications.png` (2x; Do Not Disturb chosen, 12-hour clock). No reference shows a program's page.

## 2. Page [VERIFIED — NotificationCenterPref.nib]

668 × 490. Frames from the upper left corner:

| Part | Frame | Notes |
|---|---|---|
| Intro | 17, 20, 631 × 40 | 13 pt, wraps at 627 |
| List | 20, 72, 232 × 361 | bezel 1; row height 40, spacing 2; one column |
| Detail box | 260, 73, 385 × 361 | an `NSBox` whose frame is 257, 70, 391 × 367 |
| "Sort Notification Center:" | 17, 453, 157 × 17 | |
| Its pop-up | 177, 450, 90 × 26 | "Manually", "By time" |
| Help | 622, 451, 25 × 25 | |

## 3. List [VERIFIED — `NCPrefTableController`, `NCPreferences`]

- Rows: Do Not Disturb, the heading "In Notification Center", its programs, the heading "Not In Notification Center", its programs. Both headings are always there (`setAppOrderList:` @0x60ca).
- Heights (`tableView:heightOfRow:` @0x8ad5): heading 22, program and Do Not Disturb 39. A heading cannot be chosen.
- It is a source list, and AppKit adds to a heading's row [measured on the reference]: rows are 41 apart, and a heading takes 31, with a line of `#cccccc` 5 below its top. [INFERRED] The second heading is the same. The chosen name is bold and white on a shadow; the row is CoreUI's source list gradient ([General pane](RE_SPEC_GeneralPane.md) §7).
- Program row: icon 32 at (9, 4); name 13 pt at 48; summary 11 pt under it, device white 0.64, white when chosen. Without a summary the name stands in the middle (`titleHeightConstraint` 19 → 0). Heading: 11 pt bold at 5, rgb(0.459, 0.506, 0.573).
- Summary (`_summaryText` @0xa1cf): of "Badges", "Sounds" and "Banners" or "Alerts", those that are on, joined with ", ". The style "None" adds no word. Do Not Disturb has none.
- The pane opens with Do Not Disturb chosen (`_finishIntialLoad:` @0x5147).
- Rows are dragged, one program at a time, also between the two groups, which changes "Show in Notification Center" (`acceptDrop` @0x9110). Nothing can be dropped above row 2 (`validateDrop` @0x9067). The same change by the checkbox puts the program at the end of the other group.

## 4. Do Not Disturb page [VERIFIED — NCPrefDNDViewController.nib, 381 × 365 in the box]

| Part | Frame in the box | Notes |
|---|---|---|
| "Scroll down in Notification Center to turn on Do Not Disturb." | 17, 18, 223 × 34 | 13 pt |
| "Banners and alerts will be hidden and notification sounds will be silenced." | 17, 57, 226 × 28 | 11 pt, disabled colour |
| Picture | 261, 20, 103 × 61 | `ncpref-dnd-sample`; over it "Do Not Disturb", 7 pt, rgb(0.431, 0.522, 0.690), at 16, 40, 63 × 9 |
| "Turn on Do Not Disturb:" | 17, 99, 344 × 17 | |
| "From:" | 30, 127, 59 × 18 | checkbox |
| from / "to:" / to | 95, 119, 88 × 27 / 185, 127, 21 × 17 / 211, 119, 88 × 27 | hour and minute, with steppers |
| "When mirroring to TVs and projectors" | 30, 151, 259 × 18 | on by default |
| "When Do Not Disturb is turned on:" | 17, 182, 343 × 17 | |
| "Allow FaceTime calls from:" and its pop-up | 30, 205, 189 × 18; 223, 202, 90 × 26 | enabled only with `faceTimeSPIAvailable` |
| "Allow repeated calls" and its note | 30, 229, 148 × 18; 49, 253, 311 × 28 | the same |

- The picture is a button: it opens Notification Center with the Do Not Disturb row in view (`dndGraphicPressed:` @0x13780 posts `com.apple.notificationcenter.showdnd`).
- Defaults are 22:00 and 7:00 (`initWithName:` @0x11ac0). The fields stay usable while the checkbox is off.
- Kept in `com.apple.notificationcenterui`, this host only: `dndStart` and `dndEnd` in minutes after midnight, absent while the checkbox is off; `dndMirroring`, absent when on. The binary also has `dndEnabledDisplaySleep`, but the nib has no control for it.

## 5. A program's page [VERIFIED — NCPrefAppDetailController.nib, 393 × 366]

| Part | Frame | Notes |
|---|---|---|
| "%@ alert style:" | 18, 18, 357 × 17 | |
| Three pictures | 10, 45, 374 × 87 | cells 123 × 87, 2 apart: "None", "Banners", "Alerts" |
| Explanation | 21, 143, 351 × 42 | 11 pt: "Banners appear in the upper-right corner and go away automatically. Alerts stay on screen until dismissed." |
| "Show notifications on lock screen" | 18, 191, 232 × 18 | |
| "Show message preview" and its pop-up | 18, 213, 166 × 18; 188, 210, 129 × 26 | "always", "when unlocked"; disabled with the box off |
| "Show in Notification Center:" and its pop-up | 18, 253, 199 × 18; 221, 250, 135 × 26 | "1 Recent Item", "5 …", "10 …", "20 Recent Items" |
| "Badge app icon" | 18, 275, 119 × 18 | |
| "Play sound for notifications" | 18, 297, 194 × 18 | |

- Only Mail and Messages have the preview row (`setRepresentedObject:` @0xc8ed removes it for the rest). [INFERRED] The rows below then stand 8 under the lock screen box, by the nib's `>= 8` constraint: "Show in Notification Center" at 213, then 235 and 257.
- The chosen style's title is white with a shadow, `darkGray`, one down, on a lozenge from three pictures (`ncpref-selected-style-left/-middle/-right`, 20 high). Its width is `min(w, max(w − 40, title + 20))` (`drawTitle:withFrame:inView:` @0xc234).
- [INFERRED] In a cell the picture stands 3 from the top, and the lozenge 65: `NSButtonCell` lays them out, and no reference shows this page.
- With the lock screen box off the preview's pop-up is hidden (binding `hidden: hiddenFromLockscreen`), not greyed.
- Any other count than 1, 5, 10 or 20 shows as the next larger choice (`transformedValue:` @0xb95a).
- "Notifications…" (Twitter, Facebook) and the Share Buttons page need Apple's accounts; not ported.

## 6. Linux mapping

- Programs: those whose desktop entry says `X-GNOME-UsesNotifications=true`, and any that has sent a notification.
- Keys of `[notifications]`: `docs/configuration.md`. Theme: `[settings.notifications]`, `docs/themes/programs.md`.
- The box is ArtFile's `groupbox-primary`, 391 × 367 with 3 empty points at the sides, 2 above and 4 below; the steppers are `littlearrows-clear-regular-vertical` [VERIFIED, artwork and reference].

## 7. Gap table

The pane before this work held only choices of the port's own (Mountain Lion style, launch button, sidebar style). Those keys still work in the user's file; they have no control here.

| Original | Evidence | Port | State |
|---|---|---|---|
| Page, list, box, sorting, help: frames | nib, §2 | `notifications-pane.cpp` | done, compared at 2x |
| Two groups, dragging between them | §3 | `ProgramList`, `moveProgram` | done; tried with a pointer |
| Do Not Disturb page | §4 | `buildQuietPage` | done, compared at 2x |
| Hours | §4 | `quiet_*`, `quietState` | done |
| When mirroring | §4 | kept only | nothing in the compositor mirrors |
| FaceTime calls, repeated calls | §4 | greyed, as the original without FaceTime | no equivalent |
| Alert styles, badge, sound, recent items | §5 | `buildProgramPage`, `Banners.qml`, `Dock.qml` | done; the page has no reference picture |
| Lock screen, message preview | §5 | `LockNotifications.qml` | done; the preview row is for programs of the kinds Email, InstantMessaging and Chat |
| Help | §2 | button | does nothing |
| Twitter, Facebook, Share Buttons | §5 | none | need Apple's accounts |
| Pictures in Graphite | the lozenge has no Graphite twin | row only | done, not looked at |

Compared 2026-12-30 with the reference at 2x (Aqua, active): every part within 1 point. Difference left: the page stands half a point higher. Tests: `settings-frame` (`notifications_are_the_nibs`), `notification-programs`, `test_about_theme.py`. Not looked at: Graphite, dark, 1x.
