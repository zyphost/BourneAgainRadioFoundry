<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->
# Code themes: eight editor color schemes, with color on Home's elements

The second of two pull requests (the owner's choice "A", 2026-12-19). It builds on the first,
`2026-12-19-caller-prominence-design.md` (branch `feat/caller-prominence`), which makes the caller line bigger.
This branch, `feat/code-themes`, starts from that one. The caller's font, the YSF prefix and the DMR talker alias
name belong to the first pull request; this one only colors what it draws.

## Intent

The owner wants some "candy" on the radios: themes that match the color schemes programmers know from their code
editors, with more of the screen in color, above all the single-channel Home screen. Today every theme draws Home's
text in one text color, plus the meaning colors (TX red, RX green, warnings amber). The owner picked eight schemes:
Monokai, Sunburst, Xcode Midnight, Dracula, Solarized Dark, Nord, Gruvbox and One Dark. After seeing simulator
previews of all eight on both radios (`~/Dropbox/HAM/BARF-previews/code-themes/`, rendered from the throwaway branch
`spike/code-themes` f4eb2f15e), the owner said "keep all eight".

## Goals

- **Eight new themes** in Settings > Display > Theme, after Mono Cyan, in this order and with these names:
  Monokai, Sunburst, Xcode Midnight, Dracula, Solarized Dark, Nord, Gruvbox, One Dark.
- **Home's elements in the scheme's colors**, like syntax highlighting: the channel number, the channel name, the talk
  line, the detail line under it, the zone line, the dBm reading and the caller each take one of the scheme's colors
  (table below).
- **Meanings stay:** TX, RX (the RX pill, the signal meter) and warnings use the scheme's own red, green and
  orange or yellow. No decorative element uses a meaning color.
- **Every existing theme draws exactly as today**, pixel for pixel. The gallery's PNGs for the existing themes don't
  change in this pull request, in any of its geometries (16-bit, 16-color and 1 bpp).
- **Right colors on 16-color panels with smoothed fonts** (`240x320i10x5` in the simulator): every element in its own
  color, with the text edges as smooth as today.
- Both of the owner's radios get them: under `CONFIG_UI_EXTRA_THEMES`, already on for both.

## Non-goals

- Light variants (Solarized Light and the like), user-picked colors, or a color setting per element.
- Color for menus and lists beyond each scheme's base colors (text, dim text, focus row, highlight).
- New screens or layout changes. The caller's size is the first pull request.
- Changing any existing theme.

## Anti-goals

- An existing theme that looks different after this.
- A decorative color that reads as a meaning: a green channel name next to the RX pill, an orange detail line that
  looks like a warning.
- A wrong color on a 16-color panel because the palette ran out (seen in the spike, below).
- Translated theme names: they are proper names.

## Constraints

- Stored theme numbers are never renumbered (FORK.md, fork-owned numbers). The new ones are 30..37 in the order above
  (`UI_THEME_MONOKAI` .. `UI_THEME_ONE_DARK`); `UI_THEME_LAST` becomes 37. They are stored like the other fork themes:
  `settings_t.theme_x` holds the number, and theme bits 0-1 hold the nearest upstream theme, Dark for all eight.
  Firmware that doesn't know them shows Dark.
- Code that means "a one-color theme" (Night colors, Mono) keeps ending at Mono Cyan (29), not at `UI_THEME_LAST`.
- `CONFIG_UI_EXTRA_THEMES` builds them; the build stays clean with it off. Zero warnings in every `tools/ci.sh`
  configuration.
- Flash: the spike cost 1,164 B on the owner's radio with the least free flash (about 8 KB free after). Store the
  colors as RGB565 (2 bytes each, half the spike's table).
- Theme names are `TRX` (untranslated) and need no catalog entries.
- Upstream's principle P5 ("colors carry meaning only", `ui_screens.h` above `ui_colors_t`) gets a fork exception:
  in a code theme, decoration may use the scheme's colors that carry no meaning. Recorded in the UI spec's theme
  section and in FORK.md.

## Approaches

| Decision | Options | Outcome |
|---|---|---|
| Packaging | One pull request with the bigger caller; or the caller first, then the themes | **Two**, the caller first (owner) |
| Palette slots on 16-color panels | Only the code themes keep more slots for solid colors; or every theme does | **Code themes only** (owner): every other theme stays byte-identical, and the gallery doesn't churn |
| Where element colors live | New roles in `ui_colors_t`, set by each theme; or tests for a code theme at each drawing site | **Roles** (my call): drawing code names a role, the theme decides its color, one place per theme |

## The design

### Color roles

`ui_colors_t` gains six roles. Every existing theme sets them to the colors those elements draw with today, which
keeps those themes identical:

| Role | Element | Existing themes |
|---|---|---|
| `zone` | Home's zone line ("Local repeaters"); a VFO's stays `warn` | `fg` |
| `name` | the channel name on Home; the DMR call screen's alias line | `fg` |
| `talk` | the talk line ("→TX DG 00 DN", "→TG 3100 USA"); the DMR call screen's TG line | `fg` |
| `chip` | the detail line ("1W RX DG 00", "T100.0 25k 1W SQ5"), except its warnings (`warn`); the DMR call screen's GPS line | `fg` |
| `caller` | the caller: Home's live caller line, Home's last heard, the DMR call screen's big name while receiving | live caller `rx`, others `fg` |
| `dbm` | the dBm reading on Home and the DMR call screen | `fg` |

The channel number keeps its existing role `chnum`. A code theme sets `chnum` and `dbm` to the scheme's number
color. Where the dual watch view draws the same elements (a channel name, a caller), it uses the same roles.

### The eight palettes

Colors from each scheme, as 0xRRGGBB (stored as RGB565). "Signature" is the filled status bar's color, the splash's
ink and the rain's "Theme" color. "Focus" is the selected row's background.

| Theme | bg | fg | dim, zone | line | hint row | TX | RX | warn | number, dBm | name | talk | chip | caller | signature | focus |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Monokai | 272822 | F8F8F2 | 75715E | 49483E | 3E3D32 | F92672 | A6E22E | FD971F | AE81FF | 66D9EF | E6DB74 | AE81FF | F8F8F2 | E6DB74 | 49483E |
| Sunburst | 000000 | F8F8F8 | AEAEAE | 333333 | 1A1A1A | EF4F4F | 65B042 | E9C062 | 3387CC | 89BDFF | E28964 | 9B859D | F8F8F8 | 89BDFF | 2C3033 |
| Xcode Midnight | 000000 | FFFFFF | 8E8E93 | 2F2F2F | 1C1C1C | FF2C38 | 41CC45 | E67D2A | 786DFF | 00A0FF | D31895 | 786DFF | FFFFFF | 00A0FF | 262626 |
| Dracula | 282A36 | F8F8F2 | 6272A4 | 44475A | 343746 | FF5555 | 50FA7B | FFB86C | BD93F9 | 8BE9FD | F1FA8C | FF79C6 | F8F8F2 | BD93F9 | 44475A |
| Solarized Dark | 002B36 | 93A1A1 | 586E75 | 073642 | 073642 | DC322F | 859900 | B58900 | D33682 | 268BD2 | 2AA198 | 6C71C4 | EEE8D5 | 268BD2 | 073642 |
| Nord | 2E3440 | D8DEE9 | 616E88 | 434C5E | 3B4252 | BF616A | A3BE8C | EBCB8B | B48EAD | 88C0D0 | 8FBCBB | 81A1C1 | ECEFF4 | 88C0D0 | 434C5E |
| Gruvbox | 282828 | EBDBB2 | 928374 | 504945 | 3C3836 | FB4934 | B8BB26 | FE8019 | D3869B | 8EC07C | FABD2F | 83A598 | FBF1C7 | FABD2F | 504945 |
| One Dark | 282C34 | ABB2BF | 5C6370 | 3E4451 | 2C313A | E06C75 | 98C379 | D19A66 | C678DD | 61AFEF | 56B6C2 | C678DD | DCDFE4 | 61AFEF | 3E4451 |

Sunburst has no true red of its own; its TX is a plain red (EF4F4F) and its warnings gold (E9C062), so that TX,
warnings and the orange talk line stay apart.

The remaining `ui_colors_t` fields, as the spike set them: `idle` = dim; `priv` = the name color; `pill_fg` and
`pill_dark_fg` = bg (dark words on the bright pills and status bar); `idle_fg` = fg; `strip_warn` = bg.

### Highlight color and the status bar

- Highlight color **Default**: the scheme's own colors (signature status bar, its number color, its focus row).
- Any other highlight color: that color for the selected row, the channel number and the filled status bar, as under
  Dark (`accent_apply`'s tables). Everything else keeps the scheme's colors: the hint row, `dbm` and the other roles.
- The splash and the rain take the signature color whatever the highlight color.
- **Filled status bar Off:** the plain strip, as under Dark.

### Splash and rain (my calls)

- The BARF splash draws in two colors: today a theme with more than two gets Night (green)'s. A code theme draws it
  in its own background and signature color, so the splash follows the theme.
- Rain color **Theme** under a code theme: the signature color (today "green under any other theme").

### 16 colors and smoothed fonts

A 16-color panel with smoothed fonts (`GFX_INDEXED` and `CONFIG_FONT_AA`) keeps `PAL_SOLID_RESERVE` (4) palette
entries for solid colors; smoothed text edges take the rest as they come. A code theme draws about 12 solid colors on
Home, so in the spike five themes drew the caller, which comes last, in a wrong color. With 9 entries kept for solid
colors every element was right and the text edges looked the same.

- `gfx` gets a call that sets the number of entries kept for solid colors (default 4).
- `ui_theme_set` sets 9 for a code theme and 4 for every other theme.
- It does nothing on other panels (16-bit color, 1 bpp, no smoothed fonts).
- The spike checked 9 on Home during a YSF call in all eight themes, and the text edges by eye on an enlarged crop.
  The builder checks every gallery screen of every code theme on the 16-color smoothed-font geometries. If a screen
  still runs out, that screen gets fewer colors (a role falls back to `fg` or `dim` there), not a bigger reserve
  (my call).
- A 1 bpp panel has no themes; its roles are all ink, as today.

### Menus and the simulator

- `v_theme` / `n_theme` (`ui_menus.c`) gain the eight, after Mono Cyan.
- The simulator's theme names (`sim_themes`, `SIM_THEME_COUNT` 18 to 26): monokai, sunburst, midnight, dracula,
  solarized, nord, gruvbox, one_dark. The gallery then renders its theme screens in the eight as well (my call: the
  gallery shows every theme; about 48 PNGs a theme).

## What's left to the builder

- The names of the role fields and of the `gfx` call, and how the palette table is laid out (RGB565). A name for the
  last Mono theme (for the one-color range) is fine.
- Nothing outside the UI lists the themes: the web pages, the `/ws` and HTTP API and the debug link pass the setting
  as a number (checked). The theme menu is a list of values, so 26 entries need no other limit.
- Which elements of the dual watch view match Home's roles.
- The tests:
  - `settingsTest`/`gfxTest`: each new number round-trips through the settings with Dark in theme bits 0-1, and a
    number past 37 falls back to Dark.
  - Every existing theme's roles equal the colors those elements had before.
  - A code theme never uses its RX, TX or warning color for `zone`, `name`, `talk`, `chip`, `caller` or `dbm`.
  - On a 16-color smoothed-font panel, Home in each code theme draws every role in its exact color (the spike's
    failure).
  - A `uiFlowTest` flow that picks a code theme in Settings and checks Home.
- The docs: `docs/spec/ui.md` (the theme section, the rain and splash colors, the P5 exception),
  `docs/user/17-settings.md` (the Theme row), README's theme list, FORK.md (theme numbers 30..37, the P5 exception),
  `docs/feature-matrix.md`'s cost row for `CONFIG_UI_EXTRA_THEMES` if it lists one, `CHANGELOG.md`.
- The gallery regenerated: the new themes' PNGs added, no existing theme's PNG changed.
