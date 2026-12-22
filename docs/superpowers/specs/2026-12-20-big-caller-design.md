<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# Extra-large caller

2026-12-20. A new display option the owner asked for after using the code themes. Mockups of the dual watch screens
were made with the radio's own drawing code (a throwaway build) and shown to the owner, who chose from them.

**Changed 2026-12-21 (the owner's decision).** The callsign scaled to fill the screen, with its sizes Small, Medium and
Max and a stored copy to draw it fast enough, was built and measured, then dropped: it made a call's frames about 80 ms
longer on one of the radios and cost 3 KB of flash and up to 8.6 KB of RAM. What ships instead is one setting, Caller
ID size: Small is the usual caller line, Large the channel name's font, already in the firmware. The screens and the
rules for when it applies are the ones below, except that the size is a font's (`docs/spec/ui.md` 2.7 is the
specification); nothing is scaled and the scaler stays the splash's own.

## Intent

The owner wants to read who is calling from across a room. Today the caller is drawn in the small or large font,
the same size as the other lines. With the option on, while a call comes in the caller's callsign takes as much of
the screen as can be spared from the rest, and the screen goes back to its usual layout when the call ends.

## Goals

1. **An on/off option**, Settings > Display, off by default. Off, every screen draws exactly as today.
2. **Only while a call comes in.** When the call ends the screen goes back to its usual layout, call history
   included.
3. **What is drawn large: the callsign**, the first word of the caller as shown (a DMR caller's database or alias
   text starts with it; a YSF, P25 or NXDN caller is the callsign or ID alone). A caller with no name is its ID, as
   today. The rest of the name is left out of the large line.
4. **Shrink to fit** (owner's choice over scrolling and wrapping to two lines): the callsign is drawn whole, at the
   largest size whose width fits the screen and whose height fits the room it is given. A long callsign
   (`VE3/Q1ABC`, 9 characters) comes out smaller than a short one, never cut or moved.
5. **Where it is drawn:**
   - **Single-channel, DMR:** the receive call screen. The callsign as large as fits between the title and the lines
     that stay (the ID and timeslot, the alias, the talkgroup, the signal); the rest of the name on its own line
     under it in the large font.
   - **Single-channel, YSF, P25 and NXDN:** Home's caller under the signal meter and the activity area under it
     (the call history) give their room to the callsign.
   - **Dual watch, two panes:** the lines under the panes (the "Receiving on B" line with its meter, then the last
     calls) give their room to the callsign, with the receiving pane's letter in a small box in front of it. The
     receiving pane is still marked by its filled box, the RX pill and its name in the RX color.
   - **Dual watch, the list of three to five slots:** the line under the rows and the last calls give their room in
     the same way, with the slot's number in the box.
6. **One line of history where there is room** (owner's choice, from the mockups): under a dual watch view or Home's
   activity area, the newest earlier call keeps one line under the callsign when the callsign is still at least 3
   times the small font's height with that line taken; otherwise the callsign takes the whole room. The DMR call
   screen has no history.
7. **Only where it helps:** where the room would give a callsign no taller than what the screen draws today (a
   160x128 panel's two-pane view has a single line under the panes), the screen stays as it is.
8. **Colors:** the callsign in the live caller's color (`ui_col.caller_live`: the RX color, or a code theme's caller
   color). In a one-color theme and on a 1 bpp panel, strictly two colors: no blended edge shades (owner: Mono themes
   have no third shade).

## Non-goals

- No scrolling, no marquee, no second line for a long callsign.
- No change while transmitting, on the TX call screen, or in the large-text views (Settings > Display > Large text).
- No new font data: the large size is drawn from the existing largest font, scaled smoothly as the boot splash draws
  its text.
- Not a per-radio choice: the same rules on every display; the sizes follow from each display's room.

## Anti-goals

- A callsign cut short or ellipsized: the point is reading it at a glance.
- A third color or blended shade in a Mono theme.
- A code theme's screen that runs out of palette entries on a 16-color panel (the layout check must stay at 0
  problems with the option on).
- Anything changing with the option off.

## Constraints

- Flash: a `CONFIG_` switch for the feature (`config/features.mk`, `core/config.h`), on by default where it fits.
  The 160x128 radios have about 8 KB free, 4.5 KB in their maximal build. The smooth scaler now in the boot splash
  (`text_smooth`, under `CONFIG_BARF_SPLASH`) moves to shared code that both switches use, so neither pays twice.
- Settings: bit 1 of the fork's `disp_flags` (settings byte 416; bit 0 is Dim during receive). No layout change. A
  `UI_SET_` id after the last fork id (`UI_SET_VOICE_EQ`), recorded in FORK.md's table.
- Translations: the option's label and values in every catalog (`core/ui/lang/*.po`).
- RTOS-free drawing code, host tests, the gallery and the layout check as for any UI change (AGENTS.md).

## Approaches

- **Long callsigns.** Shrink to fit (chosen), a back-and-forth scroll at a fixed size, or two lines split at the
  `/`. Scrolling never shows the whole callsign at once and reads worse from a distance; two lines need more room
  than most screens have.
- **Dual watch placement.** Unchanged dual watch; the room under the panes or rows (chosen); the receiving pane
  taking the screen with the other shrunk to one line. The last is the most work and changes dual watch's layout
  the most.
- **History during a call.** None, or one line kept (chosen with the 3x rule above, the owner's "maybe 1 line").
- **Drawing the large text.** The splash's smooth scaler (chosen: no font data, any size), a pixel-doubled font
  (blocky, only 2x steps), or a new large font (flash cost, fixed sizes).

## Settled after the builder check

A reviewer read this document as its builder would. Its questions, answered here as the designer's calls:

- **When the large layout applies.** While the call is played: on the DMR call screen `RDMR_RX` only (a call that
  is not played, `RDMR_RX_OTHER`, keeps today's screen and its line saying why); in dual watch while the pane or slot
  has `rx`. It ends with the call, not after a hold.
- **No caller yet.** The usual layout stays until the caller's text has arrived ("Receiving" is never drawn large).
  The bottom area changes once, when the callsign appears, as the caller line does today.
- **Two calls at once (two receivers).** The callsign of the pane being heard (`d->rx`); the other pane shows its
  caller in its own second row as today. The "Receiving on A and B" and ", muted" lines and the meter under the
  panes give way, as the "Receiving on B" line does.
- **Emergency.** An emergency call keeps the warning color, which wins over the caller color as it does today.
- **The callsign rule.** The first word of the caller text as shown, when that word has a digit (a callsign, or an
  ID number when there is no name); otherwise the whole caller text (a contact named "Club net"). Either way it is
  shrunk to fit, never cut. On the DMR call screen the rest of the name keeps its line in the large font, fitted as
  today, and is left out when no room is left.
- **"Only where it helps."** The large layout is used where the callsign comes out at least 1.5 times the height of
  the font the screen uses for the caller today; otherwise the screen stays as it is.
- **The history line.** The newest call in the history (the live call joins it when it ends).
- **Drawing cost.** The scaler redraws with the rest of the frame. On the slowest radio, drawing the large callsign
  must take under 10 ms a frame, measured on the radio before merge; if it doesn't, the builder uses a cheaper
  sampling (fewer coverage reads per pixel) rather than a cache in RAM.

## Left to the builder

- The option's label and values (a short state such as "Large caller: On / Off"), and where in Settings > Display.
- How the shared scaler gets the right shades on a 16-color panel and two colors on a one-color theme.
- Exactly which lines stay on the DMR call screen when room is short, keeping the ID line.
- The CONFIG switch's name and which builds have it on.
- Tests: uiFlowTest flows for each screen with the option on (the callsign drawn, the history gone and back after
  the call, the 3x rule, the one-color theme with two colors only), a check that the option off draws as before,
  the layout check with the option on in every theme.
