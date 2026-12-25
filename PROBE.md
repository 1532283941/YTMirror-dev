# Player-menu inspection (0.4.67-probe)

Development-only build; do not distribute as a stable release.

1. Open a normal video, enter the gear menu, wait for its animation to finish.
2. Touch and hold two fingers on the menu for about one second. A short haptic tick indicates a capture.
3. Tap a harmless existing switch once (e.g. an option you can restore), reopen the menu if necessary, and capture again. Capture a relevant submenu too.
4. Open Shorts, use its existing More menu and repeat the capture in both the main menu and relevant submenu.
5. Exit playback menus, enter YouTube Settings > Mirror Memory, then double-tap its search box with two fingers to export the combined TXT.
6. Restore any host option you toggled. Send the TXT and optionally screenshots of the menu.

Each manual capture snapshots visible hierarchy, controller types, native control states, matching Objective-C method/ivar signatures and object classes, plus an opt-in 25-second trace of touch/event dispatch. No private getters are invoked and no raw user text, URLs or video identifiers are intentionally recorded. The probe does not alter native actions or insert any menu items. The trace is bounded; at most 12 snapshots and 650,000 characters. Restart YouTube to clear the session. The original mirror button and its long-press behavior remain intact.
