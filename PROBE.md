# Player menu attachment probe (0.4.73-probe)

Development only. Existing automatic test row remains unchanged. All new states are local, separate for normal videos and Shorts, and reset on process restart. No real mirror or saved memory changes. No new repeating hooks or timers.

1. Settings > Mirror Memory > two-finger triple-tap search field. At the top of the Switch probe page, select ABC, Form, Auto or Renderer. None disables the new test. Selection only lasts until YouTube restarts. Done.
2. Open a normal video. Open the gear menu. The old test row should still be present, plus one new candidate if available. Observe title, control, spacing and menu animation. Tap actual switch, observe whether it updates and dismisses the menu. Reopen and confirm state. Tap the row/title, if present, and check dismissal and state again.
3. Repeat for Shorts. Then select another candidate from Mirror Memory. Repeat for all four. Do not force an unsupported candidate; if missing, log the result.
4. Independent candidates use their default colors. ABC and Auto have the native action row plus an actual switch; Form contains the actual title/switch component placed inside the verified UIButton row. Direct switch events request the existing row action; title taps update local state. No host menu rows are modified.
5. Renderer is a local test GPB message without service endpoints or entity key. Only insert a native factory result if it has safe button/handler shape and the original callback was replaced with a verified local one. Failure simply retains the original test row. No service command is executed.
6. Optionally two-finger long-press before opening playback menu and within the menu to capture more structural detail. Export TXT from Mirror Memory with two-finger double-tap search box. No History visit required.

If an app crash occurs, restart; candidate resets to None. Test each separately rather than committing all at once.