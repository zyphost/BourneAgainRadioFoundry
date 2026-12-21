<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# Dual watch in the code themes' colors, and Mono signal bars as empty boxes

2026-12-20. A small change: the owner decided both parts in conversation after a day with the code themes (#35).

## Intent

The code themes color Home's single-channel view: the channel number, the name, the talk group and the chip line
(the frequency and power, purple in Monokai) each have a color of their own. Dual watch reads mostly white and gray
instead. The frequency row and the zone are the dim color, and when a call comes in on one pane the other pane turns
all gray. The owner wants dual watch to use the theme's colors the way the single-channel view does, and the
single-channel view to stay as it is.

In a Mono theme the list of watch slots (three or more channels) draws an unlit signal bar as a line at its base and a
lit one as a filled box. The owner finds the flat line odd and wants empty boxes that fill.

## Goals

1. **Code themes, two-pane dual watch.**
   - The third row of a pane (the frequency, then the timeslot and color code or the FM chips) takes the chip color,
     as the single-channel view's chip line.
   - The zone keeps the zone color (the scheme's comment color).
   - A pane that steps back while the other pane receives (`quiet` in `dual_pane`) keeps its normal colors. The
     receiving pane is still marked by its green A/B box, the RX pill, its name in the RX color and the "Receiving on
     X" meter. Owner's choice: full color, not gray.
   - The large-text dual view follows the same rule where it steps a pane back.
2. **Code themes, the list of watch slots.** A slot's second line takes the talk color for a talk target and the chip
   color for a frequency, as the panes do (my call: the same request, the slot list is dual watch with more
   channels). The caller while a call comes in stays `caller_live`.
3. **Mono signal bars.** In the slot list, where an unlit bar would look lit (a 1 bpp panel, or a theme whose line
   color is its RX color: the Mono themes), an unlit bar is the outline of the box a lit bar fills, in the line color,
   as the receive meter (`draw_meter`) already draws it. Lit bars stay filled boxes.
   - A hollow box needs a bar at least 3 px wide. The two-line form (the DM-32UV and other 240 px panels: bars as
     wide as a small letter, 6 px) gets the outlines. The one-line form on 160 px panels such as the RT3S has 1-2 px
     bars, so its unlit bars keep the base line (my call: widening them moves the slot names in every theme).

## Non-goals and anti-goals

- No change to the single-channel view, to any theme that isn't a code theme (goals 1 and 2), or to any theme that
  isn't one-color (goal 3). Their gallery images stay byte-identical.
- No role takes the TX, RX or warning color. RX stays green (the receiving pane's name, box, pill and meter).
- No darker shades of a scheme's colors for a stepped-back pane: a 16-color panel has no palette entries for them.
- The status bar's signal icon is unchanged.

## Approaches

- **Roles (chosen).** The colors come from `ui_colors_t` roles, as #35 did: the third row from a role whose default is
  the dim color and which a code theme sets to its chip color. Whether a pane steps back to gray is a theme property
  the drawing reads (for example a flag or role set in `accent_apply`), so no drawing code tests a theme number. Every
  other theme keeps its colors by the roles' defaults.
- Testing `code_theme()` in `dual_pane` and `ui_watch.c` directly: fewer lines, but it spreads theme knowledge into
  the drawing code that #35 kept in `accent_apply`. Rejected.
- For the stepped-back pane: gray as now, full color, or darker shades. The owner chose full color; darker shades
  don't fit a 16-color palette.

## Tests

- `uiFlowTest` `code_theme_home_checks`: dual watch with no call (a pane's frequency row in the chip color), a call on
  B (A's name in the name color, its talk group in the talk color, its frequency row in the chip color), the slot list
  (a talk target in the talk color, an FM frequency in the chip color).
- `gfxTest` `test_color_roles`: the new role equals the dim color in themes 0..3 and 16..29 with every highlight
  color, and in a code theme the chip color.
- The slot list bars in a Mono theme on a 240 px panel: an unlit bar's middle is the background and its edge the line
  color; on the 160 px one-line form the base line stays. A non-Mono theme unchanged.
- Gallery: only code theme and one-color theme images of the dual watch and slot list screens change.

## Left to the builder

The role's name, how the stepped-back rule reads from the theme, and which test file holds the bar check.
