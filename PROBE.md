# Player-menu switch probe (0.4.71-probe)

Development only. The successful 0.4.70-dev native test row is unchanged. Its local test state is independent of video mirroring and memory. No actual switch is inserted.

1. On a regular video playback screen, before opening any menu, long-press with two fingers to arm the factory trace for 25 seconds.
2. Open the gear menu. With the menu visible, long-press with two fingers to capture the primary menu. Confirm that the test row still appears.
3. Tap More. Long-press with two fingers in More to capture the native switches. Note the loop video switch state. Tap that existing switch, reopen gear > More, then long-press with two fingers again to capture the opposite state. Restore the original setting.
4. In Shorts, arm on the playback screen again, open its menu and long-press with two fingers in the menu. Confirm the test row still appears. Tap it and verify dismissal.
5. Close the menu and export the TXT via YouTube Settings > Mirror Memory > two-finger double-tap on the search box. No History visit is required.

New diagnostics:
- Native action factory's existing element view and decoded ELMElement links, when exposed through verified object ivars and getters.
- A bounded summary of structural field names and boolean state values; only topology and types, never raw model payloads, user text, commands or animation asset content.
- Visible menu rows and native animated switch components, geometry, supported animation progress/duration and playing state.
- Runtime metadata for potential independently usable switch controls and Elements builders/parsers. Class existence does not establish reusability.

Inspection only runs on a manual capture or while the existing manual trace window is armed. No new constructor hooks, timer, periodic scan, menu mutation or actual switch behavior is added. Existing test insertion remains automatic.