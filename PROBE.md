# Player menu refinement (0.4.82-dev)

Both actions now appear first, ahead of the unchanged host menu entries. No duplicate title or glyph views are created. Native row title/image are adjusted directly after original layout (normal 17pt semibold, Shorts 16pt regular; 24pt icon box, 22pt medium symbol; switch unchanged). Memory uses brain.head.profile and Save Mirror Memory. Actual native label behavior and alignment need device verification.

Switch operations apply before dispatching the host tap. Row operations use the observed dialog tap before its original implementation, with a touch-up and existing native action callback as guarded fallbacks. Each action runs at most once; reject stale video IDs. Check the timestamped BEGIN/ACTION, DIALOG, DISPATCH and CALLBACK records to determine actual order. Normal native dismissal remains unchanged.

Verify both menus (first two entries, one title and glyph each), valid tap and switch behavior, immediate mirror before dismissal, no accidental operation when scrolling, reopening and remembered video state. Existing player buttons retained for comparison. Export log via two-finger double-tap on Mirror Memory search box; no arming or history visit. Review screenshots in light/dark if convenient. Production 0.4.66 untouched.
