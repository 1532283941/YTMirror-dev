# Player menu and Elements upstream probe (0.4.77-probe)

Development only. Keep the tested UIKit UISwitch and original control row unchanged; no playback or saved-memory changes. No old UIKit appearance experiment. Reference declarations from YouTubeHeader guide inspection, but no third-party files or build dependencies are included.

1. Open a normal video. Two-finger long-press the page BEFORE opening the gear menu. Open gear > More within 25 seconds, and two-finger long-press the opened More menu. Capture its current Loop video state.
2. Toggle the original Loop video switch. Reopen gear > More within 25 seconds and two-finger long-press again. Toggle it back to restore the original preference. Reopen and, if possible, capture once more.
3. Open Shorts; two-finger long-press before opening its primary menu, then open and capture the menu. Optionally verify the unchanged UIKit switch once.
4. Settings > Mirror Memory > two-finger double-tap search box to export TXT. No History visit or lab selection.

Only explicitly confirmed or header-identified selectors with matching runtime signatures are observed; no calls to unobserved builders/state setters are initiated. Output: separate capped builder, state, deduplicated identifier, factory-array and processor events; identifiers replaced with stable session-local tokens; state flags and actual store class; only byte lengths, never raw Elements data. Processor events require an active player Elements action factory. Missing hooks or absent events are reported as unverified. No polling or repeating scan.