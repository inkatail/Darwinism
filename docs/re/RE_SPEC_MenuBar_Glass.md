# Menu bar glass and Apple logo shaders — 10.9.5 CoreGraphics, verbatim recovery

Target: `CoreGraphics` (x86_64) from the OS X 10.9.5 BaseSystem, SHA-256
`2f672d67cce1c8c0fd3e80f774c526c5f35d51dcdbfde2a9ebb8558e53a5b5bf`
(external copy: `/mnt/ziom2/re-workspace/menubar-rea/bin/CoreGraphics64`).
All addresses unslid. Labels follow the repo REA policy.

## The three fragment shaders [VERIFIED]

`gl_composite_layer` (0x2f7ef2) builds its programs from GLSL source strings
embedded in `__TEXT`. The complete sources, extracted byte-for-byte from the
binary (c.strings at the given addresses, referenced from the program-creation
calls in `gl_composite_layer`):

### Bar glass — c.string at 0x835d70 [VERIFIED]

```glsl
#version 120
uniform sampler2DRect tex0;
uniform sampler2DRect tex1;
uniform vec2 whiteP;
uniform vec4 color;
uniform float gradientAlpha;
uniform float menuBarHigh;
const vec4 rampP = vec4(0.35, 0.15, 0, 0.75);
const float top_line = 0.5;

void main() {
  vec4 p = texture2DRect(tex1, vec2(0.0, 0.0));
  vec4 b = texture2DRect(tex0, gl_TexCoord[0].xy);
  float l = dot(p.rgb, vec3(0.333333));
  vec4 w = vec4(mix(whiteP.x, whiteP.y, l));
  w = (1 - color.a) * w + color.bbba;
  vec4 r = (1 - w.a) * b + w;
  float yp = 1 - (gl_TexCoord[0].y / menuBarHigh);
  float ramp = pow(yp, rampP.w);
  ramp = mix(rampP.z, 1, ramp);
  float tmpf = mix(rampP.x, rampP.y, l);
  ramp = 1.0/(-tmpf * ramp + 1);
  r *= ramp;
  vec2 tmpvec = clamp(vec2(1.5 - gl_TexCoord[0].y, (-menuBarHigh + 1.5) + gl_TexCoord[0].y), 0.0, 1.0);
  tmpvec.x *= top_line;
  r = (1.0 - tmpvec.x) * r + tmpvec.x;
  r = mix(gradientAlpha * r, b * vec4(color.r, color.r, color.r, 1.0), tmpvec.y);
  gl_FragColor = mix(r, vec4(0.5, 0.5, 0.5, 1.0), mix(0.0, color.g, l));
}
```

### Apple logo, active — c.string at 0x836180 [VERIFIED]

```glsl
#version 120
uniform sampler2DRect tex0;
uniform sampler2DRect tex1;
uniform vec2 blackP;
uniform float gradientAlpha;
uniform float appleLogoHeight;
const vec2 rampP = vec2(0.75, 0.5);
const vec2 shineP = vec2(0.6, 0.85);
const float bezelAmt = 0.6;

void main() {
  vec4 b = texture2DRect(tex1, vec2(1024, 12));
  vec4 msk = texture2DRect(tex0, gl_TexCoord[0].xy);
  float yp = 1 - (gl_TexCoord[0].y / appleLogoHeight);
  float l = dot(b.rgb, vec3(0.333333));
  b.rgb *= mix(blackP.x, blackP.y, l);
  float ramp = mix(rampP.x, rampP.y, l);
  ramp *= 0.42 * yp + 0.59;
  b.rgb *= 1.0/(1.0 - ramp);
  ramp = mix(shineP.x, shineP.y, l);
  b.rgb += msk.r * ramp;
  b.rgb *= msk.g;
  b *= msk.a;
  gl_FragColor = (msk.b * bezelAmt * gradientAlpha) * (1.0 - b.a) + b;
}
```

### Apple logo, inactive — c.string at 0x836480 [VERIFIED]

```glsl
#version 120
uniform sampler2DRect tex0;
uniform sampler2DRect tex1;
uniform vec2 blackP;
uniform float gradientAlpha;
uniform float appleLogoHeight;
const vec2 rampP = vec2(0.75, 0.5);
const float bezelAmt = 0.6;

void main() {
  vec4 b = texture2DRect(tex1, vec2(1024, 12));
  vec4 msk = texture2DRect(tex0, gl_TexCoord[0].xy);
  float l = dot(b.rgb, vec3(0.333333));
  b.rgb *= mix(blackP.x, blackP.y, l);
  b.rgb = clamp(b.rgb, vec3(0.06, 0.06, 0.06), vec3(1.0));
  float yp = 1 - (gl_TexCoord[0].y / appleLogoHeight);
  float ramp = mix(rampP.x, rampP.y, l);
  ramp *= 0.42 * yp + 0.59;
  b.rgb *= 1.0/(1.0 - ramp);
  b *= msk.a;
  gl_FragColor = (msk.b * bezelAmt * gradientAlpha * 0.5) * (1.0 - b.a) + b;
}
```

Differences active vs inactive [VERIFIED]: the inactive variant clamps
`b.rgb` to [0.06, 1.0] immediately after the black-point multiply, has no
shine term at all, and multiplies the bezel term by 0.5. Neither variant
clamps the final color.

## Textures [VERIFIED]

- `tex0` for the logo draw = the mask, uploaded with
  `glTexImage2D(GL_TEXTURE_RECTANGLE, 0, GL_RGBA8, 24*scale, 22*scale, 0,
  GL_RGBA, GL_UNSIGNED_INT_8_8_8_8_REV, &CGXMenuBarAppleMask22/44)` — memory
  order per pixel is R, G, B, A. Wrap S/T = CLAMP_TO_EDGE, min/mag = LINEAR.
  Labels `logo_1x` / `logo_2x`. Mask symbols: `_CGXMenuBarAppleMask22` at
  0x8fe670 (2112 bytes, SHA-256
  `2a840d8a823675380ab1e73d60ed386d895cf92a5fe2563ced46e13dadddd24b`),
  `_CGXMenuBarAppleMask44` at 0x8feeb0 (8448 bytes, SHA-256
  `6979f3cd4e763da90c9f327aa882a88cb74ed26886682618a740584a77ec9308`).
- `tex0` for the bar draw = the desktop strip behind the bar (pbuffer texture,
  re-uploaded per frame with `cglsTexImagePBuffer2D`), sampled NEAREST.
- `tex1` = a 1024x12 render target (FBO color attachment) holding a
  box-halving pyramid of the strip, built per frame by a chain of GL_QUADS
  draws (1024 → 512 → … → 1 in x). The bar shader samples it at (0,0); the
  logo shaders sample it at the corner (1024,12), which with CLAMP-TO-EDGE
  and LINEAR returns exactly the corner texel (1023,11).

## Logo quad geometry [VERIFIED]

From the disassembly of the logo draw in `gl_composite_layer` (dispatch slot
0x860 = glTexCoord2f, slot 0x9c8 = glVertex2f — identified by the texcoord
values spanning exactly the 24x22 mask dimensions):

- Quad size 24*scale x 22*scale, at x = (bar_x + 17)*scale, bottom-aligned to
  the bar region (y from bar_bottom - 22*scale to bar_bottom).
- Texcoords span the full mask (0..24*scale, 0..22*scale) with tc.y = 22*scale
  at the top vertex (the mask bytes are bottom-row-first, so the image
  appears upright).
- `appleLogoHeight` uniform = 22.0 * scale (literal 22.0f at 0x834bec);
  logo width literal 24.0f at 0x834be8.

## Uniform values [VERIFIED]

Set per draw from the menu-bar layer property struct (r15 in
`gl_composite_layer`):

| Uniform | Source | Values |
|---|---|---|
| bar `whiteP` | struct +32, +36 | runtime (server-set) |
| bar `color` | literals + struct +48, +52 | active: (0.59, 0.0, b, a); inactive: (0.795, 0.3, b, a) — floats verified at 0x55a8ac = 0.59, 0x834bf0 = 0.795, 0x55a8b0 = 0.3 |
| bar `gradientAlpha` | struct +64 | runtime (server-set) |
| bar `menuBarHigh` | strip height in device px | runtime |
| logo `blackP` active | struct +56, +60 | runtime (server-set) |
| logo `blackP` inactive | literals | (0.4, 0.2) — floats at 0x82d0f4, 0x834b90 |
| logo `gradientAlpha` | struct +64 | runtime (server-set) |
| logo `appleLogoHeight` | literal | 22.0 * scale |
| active flag | struct +68 (byte) | selects active vs inactive logo program and the two bar `color` variants |

Shader constants (in the GLSL sources, not uniforms): bar `rampP =
(0.35, 0.15, 0, 0.75)`, `top_line = 0.5`; logo `rampP = (0.75, 0.5)`,
`shineP = (0.6, 0.85)`, `bezelAmt = 0.6`; inactive clamp bounds 0.06/1.0 and
bezel x 0.5.

## Mask content [VERIFIED — analyzed from the symbol bytes]

24x22 RGBA, rows bottom-first in memory. Flipped to top-row-first:

- Alpha (coverage) bbox: x 3..18, y 1..18. Drawn at quad x = bar_x + 17, the
  ink lands at absolute x 20..35 pt, y 1..18 pt — matching the reference
  screenshot pixel probe (logo body x 20..34.5 pt, leaf x 27.5..30.5 pt,
  y 1..4.5 pt) exactly.
- R = shine/gloss, a vertical gradient increasing towards the bottom rows.
- G = shade multiplier (mean ~0.72).
- B = bezel/rim light; 20 px carry B > 8 outside the coverage (the outer
  glow), the rest inside.
- A = coverage.

## The tex1 pyramid sampling [INFERRED — partially inferred]

- [VERIFIED] The logo-background texel (1023,11) is written by a quad whose
  source region is x in [20 pt, 36 pt] (scale-independent mapping:
  `(20/stripWidthPx)*1024*scale`), y in [2,6] of the first pyramid level.
  20..36 pt is exactly the logo ink's horizontal bbox.
- [VERIFIED] The first pyramid level's texcoord mapping is diagonal
  (tc.y varies with dest x, not dest y), so each of its rows is identical and
  the y range [2,6] does not change the result.
- [INFERRED] The effective logo background color is therefore a bilinear
  sample near x 20..36 pt of one diagonal slice of the strip; the exact rows
  depend on the pbuffer's row orientation, which was not resolved statically.
  The port's grid average over x [20,36] pt is a clean-room equivalent of
  "the desktop color behind the logo", not a literal copy of the sampling
  pattern.
- [INFERRED] tex1(0,0) (the bar's `p`) is the end of the same halving chain:
  one average-ish color for the whole strip.

## Server-set unknowns [UNKNOWN]

`whiteP`, active `blackP`, bar `color.b`/`color.a`, and the typical value of
`gradientAlpha` are written by the WindowServer process when it creates the
menu-bar layer; they are not statically recoverable from the CoreGraphics
binary (no WindowServer binary was available in the RE workspace). The
port's theme values for these (`white = [0.6, 0.25]`, `ink = [0.3, 0.075]`,
no `color.b`/`color.a` keys, no `gradientAlpha` key) are kept as-is; their
provenance is undocumented. `gradientAlpha` scales the glass in the bar's
bottom-row mix and the logo rim; the port applies panel fade through
`qt_Opacity` instead — equivalent while gradientAlpha = 1.

## Port mapping (src/shell/shaders/, src/shell/PanelGlass.qml)

| Original | Port |
|---|---|
| bar rampP (0.35, 0.15, 0, 0.75) | `panel.glass.ramp = [0.35, 0.15]`, `ramp_power = 0.75` |
| bar top_line 0.5 | `panel.glass.top_line = 0.5` |
| bar color.r 0.59 / 0.795 | `panel.glass.bottom_line = 0.59`, `inactive.bottom_line = 0.795` |
| bar color.g 0.0 / 0.3 | `panel.glass.inactive.grey = 0.3` (active 0) |
| bar whiteP | `panel.glass.white = [0.6, 0.25]` (server-set, provenance unknown) |
| logo rampP (0.75, 0.5) | `panel.glass.logo.ramp = [0.75, 0.5]` |
| logo shineP (0.6, 0.85) | `panel.glass.logo.shine = [0.6, 0.85]` |
| logo bezelAmt 0.6, inactive x 0.5 | `panel.glass.logo.bezel = 0.6`, `inactive.bezel = 0.3` |
| logo blackP active / inactive (0.4, 0.2) | `panel.glass.logo.ink = [0.3, 0.075]` (server-set), `inactive.ink = [0.4, 0.2]` |
| logo quad 24x22 at +17 | mask drawn 24x22 at the item origin (item starts at `edge_padding = 17`); layout reserve stays theme `width = 22` (HIToolbox title metrics, verified separately) |
| inactive clamp + no shine + bezel/2 | shader branch on a new `active` uniform (this spec's fixup) |
| tex1 single-color inputs | per-draw constant `desk` varying (all vertices average the same `looked` region) |

## Live side-by-side verification (sandboxed headless session)

The shader port was verified by rendering it in an isolated headless
Wayfire + quickshell session and comparing captures against the OS X 10.9.5
reference screenshots pixel by pixel. The method is documented in
`dev/README.md` ("Headless side-by-side checks"); the worked example lives
outside git in `re-workspace/test-session/` (`run_logo.sh`, `logo_drive.py`).
All comparison artifacts stay outside the repository (zero-Apple-assets rule).

Reference-matched state: the test home's `plain.json` was patched to
`appearance.color = ""` (the theme's own blue Aqua look, matching the
reference), the `Wave.jpg` wallpaper, bottom Dock, and `ddd h:mm AP` clock.
Captures at 2880x1800 (`mode = 2880x1800`, `scale = 2`, i.e. Retina-matched
1440x900 logical). Reference left, Darwinism right, labeled, matched crops:
`cmp-bar-unlit.png`, `cmp-logo-zoom-unlit.png`, `cmp-menu-open.png`,
`cmp-logo-zoom-lit.png`, `cmp-full.png`, `cmp-arrow.png` in
`re-workspace/test-session/`.

Pixel probes (numpy on the captures vs `10-9-Mavericks-Apple-Menu.png` /
`10-9-Mavericks-Desktop.png`) — [VERIFIED] unless marked:

- Selected-row highlight blue **identical**: (88, 127, 238) in both at the
  same pixel.
- Menu vertical extent **identical**: y 44..597 device px in both.
- Per-row item text extents **pixel-identical** (Software Update… 63..308,
  App Store… 62..219, System Preferences… 63..345, Sleep 63..131,
  Restart… 65..180, Shut Down… 63..232) — real Lucida Grande is in use and
  metrics match.
- Shortcut glyphs same sizes (Force Quit ⌥⌘⎋: 24, 22, 22 px wide in both).
- Bar glass gradient at x=1000 within 1–6 units per channel.
- Unlit logo dark-pixel count 743 (reference) vs 741 (port); lit logo
  matches structurally (white glossy logo on the blue highlight).
- Menu width delta **explained, not a bug** [VERIFIED]: reference menu
  439 px wide vs port 427 px @2x. The widest row is "Log Out <user>…": the
  reference user name "shackett" spans 250 px, the test user "inkatail"
  236 px — the 14 px label delta fully accounts for the 12 px width delta
  (menus are content-sized). Right-aligned elements keep the same insets
  from the menu's right edge.
- **Known delta — submenu arrow** [VERIFIED, documented, not fixed]:
  reference arrow ink 16 device px wide (8 pt) vs port 13 px (theme key
  `submenu_arrow_shape.width = 7`); port arrow ~0.75 pt lower relative to
  identical row text. REA of the original (HIToolbox `pxm#' 250
  "MenuHierarchicalArrow"`, an 8×10 CoreUI image centred in the row, left
  edge at itemRight − 21) is recorded in RE_SPEC_Dock_MenuBar.md "The
  submenu arrow is a CoreUI image".

Expected differences (documented, not fixed): user name "inkatail" vs
"shackett" (drives the menu width), clock time, desktop icons present in
the test state, wallpaper portion visible.

Sandbox isolation note [VERIFIED]: the first run leaked the live session's
`XDG_DATA_DIRS` into the sandbox (the shell found the live
`/run/user/1000/darwinism/theme-share/sounds/...` paths). `run_logo.sh` now
exports a sandbox-local `XDG_DATA_DIRS`; the re-run resolved sounds from the
test theme's own `share/sounds/` only. Any sandboxed session started from
inside a live Darwinism session must set `XDG_DATA_DIRS` explicitly.
