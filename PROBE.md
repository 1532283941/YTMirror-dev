# Player menu attachment probe (0.4.74-probe)

Development only. Existing automatic test row remains unchanged. All candidate states are local, separate for normal videos and Shorts, and reset on process restart. No real mirror or saved memory changes. No timer, new global hook or repeating scan.

1. Settings > Mirror Memory > two-finger triple-tap search field. At top select ABC, Form, Auto, or Renderer, then Done.
2. Open a normal video gear menu, tap the actual new switch. Confirm menu closes; reopen and confirm state retained. Tap switch again, reopen, confirm opposite state. Tap the title/row, reopen, check state. In Form test both title and actual switch.
3. Repeat for Shorts. Select next candidate and repeat.
4. Renderer: the previous version created a factory result but withheld it due to existing targets. This version logs the view classes, original target/selector metadata and recognizes an actual ABCSwitch/UISwitch if present. It isolates pre-existing targets and gestures on the newly constructed detached test button ONLY, and uses a new local native action instead of the original service action. Existing row ink/gesture behavior for this renderer test may differ from native. It never provides a service endpoint or entity key. If the renderer fails the audit or cannot be wrapped safely the old test row remains and there is no candidate. Observe whether the candidate appears, whether title and switch are present, and try direct/row taps only if displayed.
5. Export TXT from Mirror Memory with two-finger double-tap search box. No History visit, More menu, or long press needed. If layout or gestures need deeper investigation, two-finger long-press in the open menu is optional.

Default colors remain untouched. If a crash occurs, restart; candidate resets to None. Do not repeatedly force an unsupported candidate.