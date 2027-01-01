# The authentication window: 10.9.5 against the port

## Status and gaps

Level 2 (see [PARITY.md](PARITY.md)), audited on 2027-01-01. Layout, words, shake and the asking program's badge are done and agree with a recording to 1-2 px.

- The program behind a request is only known when it runs `pkexec`. Other requests show polkit's own message, without a badge.
- No Details disclosure or hint line: not seen in the recording, `[UNKNOWN]` when 10.9.5 shows them.
- Graphite follows the theme's buttons and field ring `[INFERRED]`; not compared.

## 1. Artifacts

| Artifact | Version | SHA-256 | Where |
|---|---|---|---|
| SecurityAgent.xpc | 55194.4 | `96763959…8257` | `system/System/Library/Frameworks/Security.framework`, database `SecurityAgent.xpc` |
| `Authentication.nib`, `authorization.prompts.strings`, `authorization.buttons.strings` | same | | in the bundles beside it |
| Recordings `2027-01-01 02-03-06` and `13-40-11` | 10.9.5 | | outside git |

SecurityAgent draws the window, not the program that asks: Finder, System Preferences and the App Store all show the same one.

## 2. What it does

- **[VERIFIED]** Content 443 x 217 under a title bar of 22 without a title or buttons (`Authentication.nib`). Frames of picture, text, Name, Password and buttons are in the theme's `[dialog.authentication]`.
- **[VERIFIED]** The picture is CoreUI's lock with two people (SArtFile 297, 64 x 64), the asking program's icon of 32 x 32 over its lower right corner (`-[prepDialog]` @0x10000517b).
- **[VERIFIED]** Text: "NAME wants to make changes. Type your password to allow this.", or what `authorization.prompts.strings` has for the right asked for; the button's title likewise, else OK.
- **[VERIFIED]** A wrong password shakes the window: 0.4 s, 14 to each side, three swings (`_shake`), and empties the field. The window appears and goes at once, without an animation (recordings).

## 3. Port

| Part | File |
|---|---|
| Window | `src/shell/AuthenticationDialog.qml`, chosen by `[dialog.authentication] layout = "window"` |
| polkit's side | `src/shell/Authentication.qml` |
| Who asks | `src/session/bin/darwinism-asking-program` |
| Words | `data/config/plain.toml` `[authentication]`, `src/shell/AuthenticationRequests.js` |

Every program of Darwinism that needs more rights goes through polkit, so all of them get this window. Tests: `test_asking_program.py`, `test_authentication_requests.js`; by hand with the stand-in agent of `dev/test-session` (`dev/README.md`), never with the real one: failed tries lock the account.
