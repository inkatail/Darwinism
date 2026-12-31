# RE spec: the login window (OS X 10.9.5)

Source: `LoginUIKit.framework` and its `LoginUICore.framework` (BaseSystem.dmg, `/System/Library/PrivateFrameworks`), `loginwindow` (Essentials.pkg). x86_64 slice; addresses are in LoginUIKit. Lengths are points, y grows upwards as in AppKit unless said otherwise. Style 0 is the login window, 1 the screen lock, 2 the logged-in user switch panel, 3 the grey window.

## Status and gaps

Level 2 (see [PARITY.md](PARITY.md)).

- To check: the name and password panel for "Other…" and Option-Return, against "Which password panel" below.
- Stays: SDDM has a list of sessions; Mavericks has nothing like it.

## Backdrop [VERIFIED]
`-[LUIBackgroundView setGradientEnabled:]` 0x6cd3, `_updateLayers` 0x6209.
- Style 0: one radial `CAGradientLayer`, `(0.387, 0.394, 0.431)` to `(0.205, 0.208, 0.229)`, start point (0.5, 0.7), end point (1.0, 1.0). The layer is a square of the screen's longer side, centred on the screen. There is no picture and no linen. In sRGB: `#767881` to `#44454b`.
- Pictures: style 0 asks for the set with `_s1` in the name (`+[LUIButton imagesForIdentifier:style:]` 0xaf2e, `_LUICreateImageForIdentifier` in LoginUICore 0x17f7), and gets the plain one where there is none. The plain Apple and buttons, dark, are the grey startup screen's.
- The Apple (`apple_s1`, 80 x 95) is centred, one to the right, its bottom 184 above the screen's middle (0xbe7d and after).
- Style 1/2 use a noise-free "smooth gradient" picture over the desktop picture; not used at login.

## List of users [VERIFIED]
`LUIUserListViewController` 0x1bee5 / 0x1c4c5, `LUIStripView` 0x1af7f, `LUIUserView.nib`.
- One item is 178 x 146. The strip is 4, 6 or 8 items wide (712, 1068, 1424), the widest for which the screen is wider than strip + 112 (56 + 32 + 24). Its frame starts at `height / 2 - 119` from the bottom and is 160 high.
- Items are centred when they all fit. More than fit: arrows (`shiftLeft/Right`, 24 x 25) at the two ends, 74 below the top of the frame, and `magicPocketShadowLeft/Right` at the edges.
- In an item: picture 92 x 92 at (43, 54), so its top touches the item's top; name 13 pt Lucida Grande (`.LucidaGrandeUI`), at most 140 x 35, centred, its top 5 below the picture. White, shadow black 80 %, offset (0, -1).
- Logged-in people have `loggedInBadge` (18 x 18) left of the name, 2 apart; the pair is centred.
- Keyboard: arrows move a highlight, `avatarSelection-1line` (140 x 141) or `-2lines` (140 x 160), top aligned with the strip and centred on the item; letters jump to a name; Return picks. Holding the mouse on a picture darkens it (black 33 %).

## Choosing someone [VERIFIED]
`focusOnUser:usingPanelStyle:` 0x1d1c9, `-[LUIStripView focusOnItem:]` 0x19bb3.
- 0.5 s, ease-in-ease-out: every item slides by the distance that brings the chosen one to the centre; the others fade to 0 and are then hidden. Going back runs the same thing in reverse.
- The badge gives way to the `exit` button (18 x 18, a back arrow, `exitPressed` while held) left of the name, unless there is only one item. Its key is Escape.
- The password field is centred, its panel's origin `height / 2 - 175` from the bottom, 192 when the name needs two lines (constants 0x304c8).

## Password field [VERIFIED]
`LUIUserPanelController` 0xf25f, `LUISecureTextFieldView` 0x13013, 0x13570.
- 164 x 30 view drawn from the nine `textfield-*` pictures; text inset 3 left, 18 high, 10 less on the right; placeholder "Password". Focus ring drawn around it.
- Once something is typed the `go_s4` arrow (16 x 17) shows at the right end, as far from the edge as from top and bottom; `goPressed_s4` while held. Empty and a hint exists: `passwordHint`, which opens the hint popover. While checking: a spinner in the same place.

## Wrong password [VERIFIED]
`LUIShakeAnimator` 0x218f6 / 0x219fe: the panel shakes sideways with AppKit's own `_NSShakeForAuthenticationFailureDuration` (0.4 s) and `...Amplitude` (14), then the field is emptied. For the part t of that time it is off by `14 * sin(6 pi t)`, times `exp(-0.8 t)` in the second half (`-[NSAnimation currentValue]`, curve 4).

## Buttons at the bottom [VERIFIED]
`LUIButtonViewController` 0x984d, `-[LUIButton sizeToFit]` 0xac89.
- Sleep, Restart, Shut Down: 32 x 36 pictures (`sleep_s1`, `restart_s1`, `shutDown_s1`, each with `Pressed`, `Focused`, `FocusedPressed`; one that is disabled is the same picture, dimmed), title below. Picture box at least 34 x 34, title baseline 18 below it. 13 pt system font, white 55 %, shadow black 40 %, offset (0, -1), blur 2; pressed `#f0f0f0`, no shadow.
- Origin 35 from the bottom. The space between the buttons is 64 at login (90 in the other styles), widened evenly until titles are 20 apart; the row is centred on the pictures of its first and last button.

## Top right [VERIFIED]
`LUIStatusViewController` 0x8351: right to left clock, Wi-Fi, battery, input menu, Safe Boot, information; 8 apart, 10 from the right edge, 22 high, touching the top. 14 pt menu bar font, white 55 %, shadow black 40 % (0, -1) blur 2; status pictures white 65 %. Clicking the clock goes through more information about the computer.

## Which password panel [VERIFIED]
The login process is `CoreServices/SecurityAgentPlugins/loginwindow.bundle` (not encrypted); addresses are in it.
- Panel style 0 is the password alone, style 1 is name and password.
- Someone chosen from the list gets style 0 (`_focusOnUser:` 0x15fa4), also after a wrong password (`_loginFailed:` 0x16bfb) and in the user switch panel (0x17da8). A smart card user's field says "PIN".
- "Other…" gets style 1 (0x15fa4), and so do Option-Return in the list (`_optionReturnPressed` 0x13653) and a login window that shows no list (`_showNameAndPassword` 0x1784e, without a picture).
