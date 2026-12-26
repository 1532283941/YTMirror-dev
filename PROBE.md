# 0.4.85-dev

The verified player menu, playback and memory data semantics are unchanged.

Native feedback experiment: select a disposable video in Mirror Memory, wait 2 seconds, select another, deselect the first, scroll away/back, then cancel. The native grid feedback controller is invoked once per selected card binding and hidden on deselection/reuse/exit. No forced feedback view visibility, no artificial touch, no custom background and no repeating timer. Two read-only post-trigger samples at 0.35 and 1.2 seconds identify automatic hiding or a failed trigger. If visual selection fails, do not clear important items. Reopen the list and repeat in both themes if convenient. No history or playlist test required.

Layout remains as 0.4.84-dev, with provisional defaults from the last export: side 16, bottom 38, gap 16, width Auto, height 48, font 16, icon 18 (pt). Two-finger long press on search opens the tuner; two-finger double tap exports the log. Verify selected count, cancellation, native individual swipe clear and no visual carryover to a recycled card. Production 0.4.66 unaffected.