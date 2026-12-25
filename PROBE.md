# Player-menu experiment (0.4.69-dev)

Development-only. Keep the original mirror button and all playback/memory behavior. The test action changes only in-process test state, not mirror settings. No source is published to the stable repository.

## Test insertion
- Start in Shorts (the plain native menu is more likely to have an existing callback signature).
- Two-finger long press on the playback screen BEFORE opening the menu to arm factory tracing for 25 seconds.
- Open the Shorts menu. Wait for animation, then two-finger long press to capture native structure.
- Three-finger long press on the screen while the menu is open. If the exact menu and supported native handler signature are recognized, one experimental action "YTMirror 测试" with "关闭" or "开启" is appended. A medium haptic tick indicates the native action array accepted it.
- Tap the new row, note whether the menu dismisses. Reopen the menu and three-finger long press again: the test state should have changed. No automatic insertion occurs on reopening.
- Repeat in a normal video, ideally in the same fullscreen orientation as the previous probe. Do not expect insertion in More or unrelated menus. If recognized shape, API signature or callback cannot be verified, the test silently skips and logs the reason.

## Factory trace
In a normal video, dismiss menus. Two-finger long press on playback, then immediately open the gear menu > More. Two-finger long press on More, then toggle a harmless existing switch. Reopen and capture its changed state; restore original host setting. Under 25-second manual trace, the probe records selected native renderer-to-action factory call names, model classes and supported callback signatures, never calls a host callback or logs arbitrary titles, URLs or player identifiers. A two-finger capture does not add a test action.

Export combined TXT via YouTube Settings > Mirror Memory, double-tap search box with two fingers. Original two-finger capture limit: 12 snapshots; factory trace max 65 calls per capture; touch/action trace remains bounded. If test fails/does not appear, export the log anyway.