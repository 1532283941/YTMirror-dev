# Player menu and Elements upstream probe (0.4.75-probe)

Development only. The three independent host switch tests, detached toggle-renderer experiment and switch lab have been removed from this build. The previous build remains a separate fallback. Original local control row and one UIKit UISwitch test are automatically appended to verified primary menus only. Both have separate normal and Shorts local state, reset on restart. No playback or memory changes. UIKit uses default colors and intrinsic size.

1. In a normal video, two-finger long-press the video or surrounding page before opening the gear menu (25-second trace window). Open gear, observe the iOS switch test, tap the switch, reopen and confirm its state. Tap the title, reopen and confirm its state again.
2. Open gear > More. Two-finger long-press the menu to capture existing Elements nodes and arm the next trace. Toggle the original Loop video switch, then reopen gear > More within 25 seconds; capture the opposite state with another two-finger long-press. Restore the original preference.
3. Repeat step 1 in Shorts with its primary menu. Two-finger long-press the open menu once to capture its visible tree.
4. Settings > Mirror Memory > two-finger double-tap search box to export TXT. No History test and no lab selection required.

The upstream probe installs only after the first explicit capture. It records class/selector metadata, known model shape, named host stack frames when available and existing node state; unsupported method signatures are metadata only. It calls original methods unchanged, does not fabricate Elements data or export raw payloads, and has no polling or repeating scan. Trace output is capped at 40 upstream events and 65 factory calls per 25-second capture window.