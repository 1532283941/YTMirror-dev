# Player menu and deep Elements probe (0.4.78-probe)

Development only. Tested UIKit switch, original control row, playback and mirror memory are unchanged. Three paths: generation, local Store state propagation, and native tap dispatch. No new UI or raw payload export. Header declarations guide the runtime inventory; they are not build dependencies.

1. Normal video: two-finger long press BEFORE opening gear. Open gear > More within 25 seconds and two-finger long press again.
2. Tap the original Loop video switch. Reopen gear > More within 25 seconds, capture again, then toggle back to restore the original preference. Reopen and capture if convenient.
3. Optional ordinary control: arm before gear and tap Playback speed (open and dismiss without changing).
4. Shorts: two-finger long press before opening menu, open menu and capture it. Tap Description if convenient, then dismiss. The UIKit local test switch may be tested as before.
5. Settings > Mirror Memory > two-finger double-tap search box to export TXT. No History visit.

DEEP CLASS/PROTOCOL: bounded, unfiltered runtime metadata; DEEP COMPONENT: weakly tracked existing components and session-local equality aliases; DEEP STORE CALL/NOTIFY: exact object-only void observers, scoped to native menu state updates or previously tracked components; DEEP TAP/COMMAND: scoped original dispatch only. The original method always executes unchanged. No raw data, original URI or command body is logged. Missing events are not evidence of absence; only a positive observation confirms a route, and asynchronous/unmatched calls may be missed. No polling.