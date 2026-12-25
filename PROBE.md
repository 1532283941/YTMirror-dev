# Player-menu inspection (0.4.68-probe)

Development-only build; do not distribute as a stable release. No test switches are inserted yet.

1. Open a normal video. Open its gear menu, wait until animation ends, then touch and hold two fingers on the menu for about one second. A haptic tick indicates capture.
2. Tap More within 25 seconds. Capture its menu.
3. Tap Loop video once, observe whether the menu closes. If it closes, reopen gear > More. Capture the opposite state, then restore the original value.
4. Optionally repeat with Ambient mode, but one switch is sufficient.
5. Open Shorts and its More menu; capture the main menu. Select a non-destructive entry such as Quality; capture its submenu.
6. Exit playback menus, enter YouTube Settings > Mirror Memory, then double-tap its search box with two fingers to export the combined TXT. Send the TXT and note whether Loop video closed the menu.

Captures inspect the visible dialog tree, native button/control states, known menu labels only, action-model arrays and linked objects, method/ivar signatures, declared boolean state, and bounded touch/action dispatch. No private method invocation, no intentional collection of video titles, URLs or video identifiers, no UI changes. The probe is limited to 12 manual snapshots, a 25-second trace after each snapshot (up to five touches and 60 dispatched actions), and 1,200,000 log characters. Restart YouTube to clear the session. Existing mirror button and memory functionality remain intact.