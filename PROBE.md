# Player-menu experiment (0.4.70-dev)

Development-only. Existing mirror button and playback/memory behavior are unchanged.
The test action changes only process-local test state, separately for regular videos and Shorts.

1. Open a normal video and tap its gear button normally. The native test action "YTMirror 测试" should appear at the end with a state label. Tap it, observe dismissal, then reopen the gear menu and confirm its state changes. Test the More and quality submenus: the test action must not appear there.
2. Open Shorts and its menu normally. Test the same behavior. No three-finger gesture is needed.
3. For targeted factory data, dismiss menus and two-finger long press on the playback screen, then open gear > More within 25 seconds. Double-finger holds on the first-level menu and More also capture visible hierarchy.
4. Toggle a harmless existing switch, reopen and capture again. Restore original option. If a test action is missing, duplicate, does not dismiss or causes a crash, report that too.
5. Exit menus, open YouTube Settings > Mirror Memory, double-tap search box with two fingers to export the TXT.

The test uses the observed detailed actionsForRenderers factory to append an action after native actions are generated, before presentation. It requires a single-use native gear-button action signal or known Shorts menu markers plus a visible reel controller. Exact action counts are not required. If scope or native ABI does not match, it returns the original actions intact. The test row is appended rather than positioned for final release. No actual native switch is created yet.

Targeted inspection is armed manually; it logs factory calls, schema field names/types, elementData class/byte length (no raw bytes), selected state fields, and menu layout. No raw protobuf or user video data is exported. Minimal bounded test-event diagnostics are recorded on menu generation and clicking the test action. No timer, polling, or periodic scan is added.