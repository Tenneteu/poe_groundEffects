# Changelog

## 1.3.0 (AHB fork)

- Every rule has its own size, from 25% to 300%. Your circles stay as they are until you change it.
- In maps where monsters have increased area of effect, the circles of freeze bubbles grow with it. Their size is an estimate, because the game gives none.
- The other circles keep using the size the game gives. Whether map modifiers are already in it is not known yet, so the plugin notes these sizes in dumps/sizes.log. Turn it off with "Record zone sizes" under Diagnostics.

## 1.2.0 (AHB fork)

- Marks the bubbles that freeze you despite "Cannot be Frozen", with a violet circle. They come from monsters and bosses with the Essence of Alacrity. The rule "Freeze Bubble" is added to your existing rules once.
- The game does not tell the size of the bubbles, so their circle is an estimate from two recorded freezes.

## 1.1.0 (AHB fork)

- When something freezes you, the plugin writes a file about it to its dumps folder: your debuffs and what is around you. This is to find the name of the bubbles that freeze you despite "Cannot be Frozen", so that a later version can mark them. They are not marked yet.
- You can turn this off with "Record what freezes me" under Diagnostics. The files stay on your PC.
- Built with the plugin SDK headers of POEFixer 438, as the original Ground Effects 1.0.9.

## 1.0.9 (AHB fork)

- Takes over the changes of the original Ground Effects 1.0.8, listed below.
- Keeps the fork's name, plugin ID, settings and "Follow Advanced Health Bars".

## 1.0.8

- Above "Most circles at once" the effects nearest to you keep their circles, the one you stand in first.
- "Only hostile effects" leaves out your own and your allies' effects (needs POEFixer 426).
- An effect whose side could not be read at first is read again instead of staying unmarked.
- The discovery list counts an effect once, and its log has every field on every line.
- Settings that cannot be saved are named in the program log with the cause, and a power loss right after a change no longer empties them.

## 1.0.7

- Built with the current plugin SDK headers (desktop 398: Path of Exile 2 1.0). Nothing changes in what the plugin does.

## 1.0.6

- Built with the current plugin SDK headers (desktop 396: the Well of Souls offers; desktop 395: merchant tab listings and item granted skills). Nothing changes in what the plugin does.

## 1.0.5

- Built with the current plugin SDK: a controller that is not XInput reports no port (-1) even when ready.

## 1.0.4

- Follows the program language (ten languages).
- A long text typed in another alphabet (Cyrillic, Thai, Chinese) is no longer cut in the middle of a letter.

## 1.0.3

- Works with the separate menu window (POEFixer 366): the host hands the plugin the right drawing context for its settings tab and for its overlay.

## 1.0.2

- Rebuilt with the updated plugin SDK headers (POEFixer 365 adds optional calls for UI control names, stash objects and tabs, wider entity scans and the host automation flag). No change in what the plugin does.

## 1.0.1

- The "?" next to a section title now sits in its own gap instead of on the section's line.
- Diagnostics now looks the same as in the other POEFixer plugins.
- The bottom of the settings tab names the plugin's original author, as in the other plugins maintained by POEFixer.

## 1.0.0

- First release maintained by POEFixer.
- Circles now stay on the ground while the camera moves instead of trailing behind it, and a circle at the
  screen edge keeps its visible part instead of changing shape.
- Much lighter on performance: each effect is read once, only possible ground effects are looked at, and the
  search is spread over frames so the game never stutters.
- New settings tab in the POEFixer style: grouped cards, explanations on every option, reorderable rules,
  restore default rules, overall opacity, and a Diagnostics section.
- Names are outlined so they stay readable on bright ground; circles get a thin dark edge.
- Discover effects lists each kind of effect once and can add a rule for it in one click.
- Settings are saved safely and automatically; your old settings are taken over.
