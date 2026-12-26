# Player menu focused probe (0.4.79-probe)

Development only. Original mirror/memory and test UIKit switch unchanged. No local Store is created or mutated. All new observers only forward the original native calls and log class names, session aliases, lengths and presence flags. C++ command pointers are never read or retained.

1. Normal video: two-finger long press BEFORE opening gear; open gear > More within 25 seconds and two-finger long press again.
2. Tap native Loop video switch, reopen gear > More promptly and capture again. Restore Loop to original state, reopen and capture again if convenient.
3. Optional: arm before gear, tap Playback speed and dismiss without changing it.
4. Shorts: arm before menu, open and capture it, tap Description and dismiss.
5. Settings > Mirror Memory > two-finger double-tap search box to share log. No History visit.

FOCUS LIVE STORE/BACKING: actual Store and backing classes. FOCUS STORE READ/subscribe/unsubscribe: matching player materialization/state/tap scope or known menu Store + known key. FOCUS GENERATION/CONTEXT: native materialization entry points and actual context types. FOCUS COMMAND/RESOLVE: synchronous scoped original command forwarding, not command contents. DEEP STORE CALL/NOTIFY remain for correlation. Separate caps; no repeating scan. Absence of an event does not establish absence of use, particularly if it is asynchronous/off-main or uses a different method.