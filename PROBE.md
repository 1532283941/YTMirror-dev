# Player-menu switch probe (0.4.72-probe)

Development only. The successful 0.4.70-dev test row and local test behavior are unchanged. No real mirror/memory changes, no actual switch insertion.

A. Standalone switch lab
1. YouTube Settings > Mirror Memory. Two-finger triple-tap the search box. The development-only Switch probe page opens. Double-tap remains log export, with a short delay to distinguish triple-tap.
2. Load each sample individually, starting with ABCSwitch. Test direct tapping, On, Off, and Read. Note whether the icon changes, animations, size and event counts. Repeat with YTFormSwitchField and YTAutonavSwitch. The latter is only a comparison sample.
3. LOTAnimatedSwitch is metadata-only; no animation model has yet been independently established. It is expected not to display.
4. Done returns to Mirror Memory. If convenient, change the YouTube theme, return to the lab and repeat. No forced theme or custom painting.

B. Elements route
1. Open a regular video, two-finger long-press playback, open gear and two-finger long-press in the menu.
2. Open More, two-finger long-press. Toggle Loop video, reopen gear > More, two-finger long-press again. Restore the original setting.
3. Shorts: test automatic test row insertion and capture its menu. Tap test row to confirm dismissal.
4. Export from Mirror Memory with two-finger double-tap search box. No History visit needed.

New structural diagnostics capture present menu wrapper field types, upper-level candidate class/method signatures, and the already-rendered Elements switch node tree and linked model/state types. No new global hooks, no construction or mutation of Elements data, no copying or exporting native assets, arbitrary text or command payloads. The standalone lab uses local test data and only creates candidate views on explicit Load.