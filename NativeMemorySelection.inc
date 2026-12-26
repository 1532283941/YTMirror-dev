// Selection belongs solely to the plugin memory section; no host commands.
static YTMirrorSearchState *MirrorSelectionState(UIViewController *settings) {
    if (!settings || settings!=MirrorGridSettings) return nil;
    return objc_getAssociatedObject(settings,&MirrorSearchStateKey);
}
// Use the same native slide exit as the single-clear handler. Limit the
// observer to visible, still-bound plugin rows in this exact collection.
static NSArray<YTMirrorNativeRow *> *MirrorExpandedMemoryRows(YTMirrorSearchState *state) {
    if (!state || state!=MirrorSelectionState(state.settings) || !state.list.window ||
        state.busy || MirrorGridDeleting || !MirrorSearchSection(state.settings,NULL)) return @[];
    NSMutableArray<YTMirrorNativeRow *> *rows=[NSMutableArray array];
    for (UIView *cell in MirrorGridVisibleCells.allObjects) {
        YTMirrorNativeRow *row=objc_getAssociatedObject(cell,&MirrorGridCellKey);
        if (row.settings!=state.settings || row.deleting || !MirrorGridIsCurrent(row) ||
            ![cell isDescendantOfView:state.list] || !row.grid.window) continue;
        UIView *slide=MirrorFindNamedView(row.grid,@"YTSlideForActionsView",0);
        if (Yes(slide,@"isExpanded")) [rows addObject:row];
    }
    return rows.copy;
}
static BOOL MirrorTouchInClearAction(YTMirrorNativeRow *row,UITouch *touch) {
    id candidate=Get(row.grid,@"swipeToRevealButton");
    if (![candidate isKindOfClass:UIControl.class]) return NO;
    UIView *button=candidate;
    if (touch.view==button || [touch.view isDescendantOfView:button]) return YES;
    // Also preserve touches on the visible native action area itself.
    return button.window && !button.hidden && button.alpha>.01 &&
        CGRectContainsPoint(button.bounds,[touch locationInView:button]);
}
static void MirrorCloseMemorySwipes(YTMirrorSearchState *state,NSString *reason) {
    SEL exit=NSSelectorFromString(@"exitActionConfirmationMode");
    for (YTMirrorNativeRow *row in MirrorExpandedMemoryRows(state)) {
        UIView *slide=MirrorFindNamedView(row.grid,@"YTSlideForActionsView",0);
        if (!MirrorMethodSignature(slide,exit,2,'v')) {
            continue;
        }
        @try {
            ((void (*)(id,SEL))objc_msgSend)(slide,exit);
        } @catch(NSException *error) {
        }
    }
}
static BOOL MirrorSelectionCellFeedbackValue(UIView *cell,BOOL value){
    YTMirrorNativeRow *row=objc_getAssociatedObject(cell,&MirrorGridCellKey);
    YTMirrorSearchState *state=MirrorSelectionState(row.settings);
    if(!row.selectionOverlay || !MirrorGridIsCurrent(row) || !state.selecting)return value;
    return NO; // Keep the outer cell from creating a second feedback layer.
}
static BOOL MirrorSelectionEnabled(UIViewController *settings) {
    return MirrorSelectionState(settings).selecting;
}
static NSSet<NSString *> *MirrorSelectionVisibleIDs(YTMirrorSearchState *state) {
    NSMutableSet *ids=[NSMutableSet set];
    id section=MirrorSearchSection(state.settings,NULL);
    for (id item in Get(section,@"items")) {
        NSString *vid=MirrorGridItemIDs[MirrorSearchMarker(item) ?: @""];
        if (vid && IsVideoRemembered(vid)) [ids addObject:vid];
    }
    return ids.copy;
}
// Only actual button subviews receive touches; the transparent region is
// not a scroll interceptor and has no background drawing of its own.
@interface YTMirrorFloatingSelectionBar : UIView
@end
@implementation YTMirrorFloatingSelectionBar
- (UIView *)hitTest:(CGPoint)point withEvent:(UIEvent *)event {
    if(self.hidden || self.alpha<.01 || !self.userInteractionEnabled || !CGRectContainsPoint(self.bounds,point))return nil;
    for(UIView *v in self.subviews.reverseObjectEnumerator){
        if([v isKindOfClass:UIButton.class] && !v.hidden && v.alpha>=.01 && v.userInteractionEnabled &&
           ((UIButton *)v).enabled && CGRectContainsPoint(v.bounds,[v convertPoint:point fromView:self]))return v;
    }
    return nil;

}
@end
static char MirrorPillStyleKey, MirrorPillStyleResultKey;
static char MirrorButtonSymbolKey, MirrorButtonMissingSymbolKey, MirrorButtonSymbolSizeKey;

// All floating controls use native textButton. The Clear count is dynamic.
// When a system symbol is unavailable, keep the original accessible title.
static void MirrorSelectionSetContent(UIButton *button,NSString *symbol,NSString *title,NSString *fallback,NSString *accessibility) {
    if (!button) return;
    NSString *previous=objc_getAssociatedObject(button,&MirrorButtonSymbolKey);
    UIImage *image=[button imageForState:UIControlStateNormal];
    if ([objc_getAssociatedObject(button,&MirrorButtonSymbolSizeKey) doubleValue]!=MirrorLayoutValues[MLIcon] || ![previous isEqual:symbol] || (!image && ![objc_getAssociatedObject(button,&MirrorButtonMissingSymbolKey) boolValue])) {
        UIImageSymbolConfiguration *configuration=[UIImageSymbolConfiguration configurationWithPointSize:MirrorLayoutValues[MLIcon] weight:UIImageSymbolWeightRegular];
        image=[[UIImage systemImageNamed:symbol withConfiguration:configuration] imageWithRenderingMode:UIImageRenderingModeAlwaysTemplate];
        [button setImage:image forState:UIControlStateNormal];
        objc_setAssociatedObject(button,&MirrorButtonSymbolKey,symbol,OBJC_ASSOCIATION_COPY_NONATOMIC);
        objc_setAssociatedObject(button,&MirrorButtonSymbolSizeKey,@(MirrorLayoutValues[MLIcon]),OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        objc_setAssociatedObject(button,&MirrorButtonMissingSymbolKey,@(image==nil),OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    NSString *display=image?title:fallback;
    NSString *current=[button titleForState:UIControlStateNormal] ?: @"";
    if (![current isEqual:display ?: @""]) [button setTitle:display.length?display:nil forState:UIControlStateNormal];
    button.accessibilityLabel=accessibility;
    // Leave native content insets and layout untouched.
}
// One native textButton, with distinct content for its normal/selected states.
// Reconfigure only when the icon size changes, not during layout or press animation.
static void MirrorConfigureToggle(UIButton *button){
    if(!button)return;
    NSNumber *size=objc_getAssociatedObject(button,&MirrorButtonSymbolSizeKey);
    if(size && fabs(size.doubleValue-MirrorLayoutValues[MLIcon])<.01)return;
    UIImageSymbolConfiguration *configuration=[UIImageSymbolConfiguration configurationWithPointSize:MirrorLayoutValues[MLIcon] weight:UIImageSymbolWeightRegular];
    UIImage *select=[[UIImage systemImageNamed:@"checkmark.circle" withConfiguration:configuration] imageWithRenderingMode:UIImageRenderingModeAlwaysTemplate];
    UIImage *cancel=[[UIImage systemImageNamed:@"xmark" withConfiguration:configuration] imageWithRenderingMode:UIImageRenderingModeAlwaysTemplate];
    NSString *normal=select?@" \u9009\u62e9":@"\u9009\u62e9";
    NSString *selected=cancel?@" \u53d6\u6d88":@"\u53d6\u6d88";
    [button setImage:select forState:UIControlStateNormal];
    [button setImage:select forState:UIControlStateHighlighted];
    [button setImage:cancel forState:UIControlStateSelected];
    [button setImage:cancel forState:UIControlStateSelected|UIControlStateHighlighted];
    [button setTitle:normal forState:UIControlStateNormal];
    [button setTitle:normal forState:UIControlStateHighlighted];
    [button setTitle:selected forState:UIControlStateSelected];
    [button setTitle:selected forState:UIControlStateSelected|UIControlStateHighlighted];
    button.contentHorizontalAlignment=UIControlContentHorizontalAlignmentCenter;
    button.contentVerticalAlignment=UIControlContentVerticalAlignmentCenter;
    objc_setAssociatedObject(button,&MirrorButtonSymbolSizeKey,@(MirrorLayoutValues[MLIcon]),OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
// Native textButton is retained, but its optional host shadow is explicitly off.
static void MirrorSelectionDisableShadow(UIButton *button) {
    SEL setter=NSSelectorFromString(@"setApplyBackgroundShadow:");
    NSMethodSignature *sig=[button methodSignatureForSelector:setter];
    if (MirrorMethodSignature(button,setter,3,'v') && [sig getArgumentTypeAtIndex:2][0]=='B')
        ((void(*)(id,SEL,BOOL))objc_msgSend)(button,setter,NO);
}
static BOOL MirrorSelectionApplyPill(UIButton *button, BOOL red, UIUserInterfaceStyle theme) {
    if (!button) return NO;
    Class cls=NSClassFromString(@"YTQTMButton");
    SEL setter=NSSelectorFromString(@"setForegroundColor:backgroundColor:");
    NSMethodSignature *sig=[button methodSignatureForSelector:setter];
    if (!cls || ![button isKindOfClass:cls] || !MirrorMethodSignature(button,setter,4,'v') ||
        [sig getArgumentTypeAtIndex:2][0]!='@' || [sig getArgumentTypeAtIndex:3][0]!='@') return NO;
    NSArray *key=@[@(theme),@(button.enabled),@(MirrorLayoutValues[MLFont])];
    if ([objc_getAssociatedObject(button,&MirrorPillStyleKey) isEqual:key])
        return [objc_getAssociatedObject(button,&MirrorPillStyleResultKey) boolValue];
    UIColor *foreground=(red || theme!=UIUserInterfaceStyleDark)?UIColor.whiteColor:UIColor.blackColor;
    UIColor *background=red?[UIColor colorWithRed:1 green:0 blue:0.2 alpha:1]:(theme==UIUserInterfaceStyleDark?UIColor.whiteColor:UIColor.blackColor);
    BOOL success=NO;
    @try {

        ((void (*)(id,SEL,id,id))objc_msgSend)(button,setter,foreground,background);
        // Preserve disabled foreground and existing native feedback behavior.
        [button setTitleColor:foreground forState:UIControlStateNormal];
        [button setTitleColor:foreground forState:UIControlStateSelected];
        [button setTitleColor:foreground forState:UIControlStateSelected|UIControlStateHighlighted];
        button.tintColor=foreground;
        UIFont *font=button.titleLabel.font;
        if (font && fabs(font.pointSize-MirrorLayoutValues[MLFont])>.01)
            button.titleLabel.font=[font fontWithSize:MirrorLayoutValues[MLFont]];
        [button setTitleColor:UIColor.tertiaryLabelColor forState:UIControlStateDisabled];
        MirrorSelectionDisableShadow(button);
        success=YES;
    } @catch(NSException *error) {
    }
    objc_setAssociatedObject(button,&MirrorPillStyleKey,key,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    objc_setAssociatedObject(button,&MirrorPillStyleResultKey,@(success),OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    return success;
}
static void MirrorSelectionApplyFloatingStyle(YTMirrorSearchState *state){
    UIUserInterfaceStyle theme=state.operationBar.traitCollection.userInterfaceStyle;
    BOOL a=MirrorSelectionApplyPill(state.selectionButton,NO,theme);
    BOOL b=MirrorSelectionApplyPill(state.clearButton,YES,theme);
    state.floatingButtonsReady=a&&b;
}
static void MirrorPlacePill(UIButton *button,CGRect frame){
    if(!button)return;
    // Bounds/center remain valid while the native press animation scales transform.
    CGRect bounds=button.bounds;bounds.size=frame.size;
    CGPoint center=CGPointMake(CGRectGetMidX(frame),CGRectGetMidY(frame));
    if(!CGRectEqualToRect(bounds,button.bounds))button.bounds=bounds;
    if(!CGPointEqualToPoint(center,button.center))button.center=center;
}
static void MirrorSelectionPositionButtons(YTMirrorSearchState *state){
    UIView *bar=state.operationBar;if(!bar)return;
    CGRect b=bar.bounds,window=MirrorButtonWindowRect(bar);
    CGFloat left=MAX(CGRectGetMinX(b),CGRectGetMinX(window)+MirrorLayoutValues[MLSide]);
    CGFloat right=MIN(CGRectGetMaxX(b),CGRectGetMaxX(window)-MirrorLayoutValues[MLSide]);
    if(right-left<44){left=CGRectGetMinX(b);right=CGRectGetMaxX(b);}
    CGFloat span=MAX(0,right-left);
    NSString *maxCount=[NSString stringWithFormat:@" \u6e05\u9664 %lu",(unsigned long)MAX(1,RememberedVideos().count)];
    CGFloat digits=[maxCount sizeWithAttributes:@{NSFontAttributeName:state.clearButton.titleLabel.font ?: [UIFont systemFontOfSize:MirrorLayoutValues[MLFont]]}].width;
    CGFloat minimum=MIN(span,MAX(44,ceil(digits)+MirrorLayoutValues[MLIcon]+40));
    CGFloat width=MirrorLayoutValues[MLWidth]>0?MirrorButtonClamp(MirrorLayoutValues[MLWidth],minimum,span):span;
    CGFloat height=MirrorLayoutValues[MLHeight],gap=MirrorLayoutValues[MLGap];
    CGFloat x=left+(span-width)/2,bottom=state.capsuleBottom;
    CGRect mainFrame=CGRectMake(x,bottom-height,width,height);
    CGRect clearFrame=CGRectMake(x,bottom-2*height-gap,width,height);
    // Keep both pill geometries identical and fixed when the clear pill appears.
    MirrorPlacePill(state.selectionButton,mainFrame);
    MirrorPlacePill(state.clearButton,clearFrame);
}
static void MirrorSelectionUpdateBar(YTMirrorSearchState *state){
    MirrorRefreshSearchPlaceholder(state);
    NSUInteger count=state.selectedIDs.count;
    state.selectionButton.hidden=NO;
    BOOL canSelect=state.selecting || RememberedVideos().count>0;
    if(state.selectionButton.enabled!=canSelect)state.selectionButton.enabled=canSelect;
    state.clearButton.hidden=!state.selecting || count==0;
    BOOL canClear=state.selecting && count>0;
    if(state.clearButton.enabled!=canClear)state.clearButton.enabled=canClear;
    NSString *clearTitle=[NSString stringWithFormat:@"\u6e05\u9664 %lu",(unsigned long)count];
    MirrorSelectionSetContent(state.clearButton,@"trash.fill",[NSString stringWithFormat:@" %@",clearTitle],clearTitle,clearTitle);
    MirrorConfigureToggle(state.selectionButton);
    MirrorSelectionApplyFloatingStyle(state);
    if(state.selectionButton.selected!=state.selecting)state.selectionButton.selected=state.selecting;
    state.selectionButton.accessibilityLabel=state.selecting?@"\u53d6\u6d88":@"\u9009\u62e9";
    MirrorSelectionPositionButtons(state);
}
// Only the plugin-owned video grid controller is driven; no custom colors or layout,
// synthetic gesture, outer-cell highlight fallback or periodic reactivation.
static id MirrorSelectionFeedbackController(YTMirrorNativeRow *row){
    if(!row.grid || ![objc_getAssociatedObject(row.grid,&MirrorGridOwnedKey) boolValue])return nil;
    id controller=MirrorReadObjectIvar(row.grid,"_touchFeedbackController");
    Class cls=NSClassFromString(@"YTTouchFeedbackController");
    if(!cls || ![controller isKindOfClass:cls] ||
       !MirrorMethodSignature(controller,NSSelectorFromString(@"triggerTouchBegan"),2,'v') ||
       !MirrorMethodSignature(controller,NSSelectorFromString(@"hideTouchFeedbackView"),2,'v'))return nil;
    return controller;
}
// Only use the specific, attached native view returned by the grid's controller.
static UIView *MirrorSelectionAttachedFeedback(YTMirrorNativeRow *row,id controller){
    if(!controller || controller!=MirrorSelectionFeedbackController(row))return nil;
    id raw=Get(controller,@"touchFeedbackView");
    Class cls=NSClassFromString(@"YTTouchFeedbackView");
    if(!cls || ![raw isKindOfClass:cls] || ![raw isKindOfClass:UIView.class])return nil;
    UIView *view=raw;
    return view.superview && [view isDescendantOfView:row.cell] && !CGRectIsEmpty(view.bounds)?view:nil;
}
static void MirrorSelectionSetFillOpacity(CALayer *fill,float opacity){
    if(!fill || fabs(fill.opacity-opacity)<.001)return;
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    fill.opacity=opacity;
    [CATransaction commit];
}
static void MirrorSelectionApplyStrength(YTMirrorNativeRow *row,BOOL capture){
    if(!row.selectionFeedbackOwned || !MirrorGridIsCurrent(row))return;
    YTMirrorSearchState *state=MirrorSelectionState(row.settings);
    if(!state.selecting || ![state.selectedIDs containsObject:row.videoID])return;
    UIView *view=MirrorSelectionAttachedFeedback(row,row.selectionFeedbackController);
    if(!view || view.hidden)return;
    id rawFill=Get(view,@"fillLayer");
    CALayer *fill=[rawFill isKindOfClass:CALayer.class]?rawFill:nil;
    if(!fill)return;
    if(capture && !row.selectionFeedbackFill){
        row.selectionFeedbackFill=fill;
        row.selectionFeedbackNativeOpacity=fill.opacity;
    }
    // Do not alter a swapped or unrelated layer, even in the tuner.
    if(fill!=row.selectionFeedbackFill)return;
    MirrorSelectionSetFillOpacity(fill,(float)(MirrorLayoutValues[MLFeedback]/100.0));
}
static void MirrorSelectionTuneStrength(YTMirrorSearchState *state){
    if(!state.selecting)return;
    for(UIView *cell in MirrorGridVisibleCells.allObjects){
        YTMirrorNativeRow *row=objc_getAssociatedObject(cell,&MirrorGridCellKey);
        if(row.settings==state.settings)MirrorSelectionApplyStrength(row,NO);
    }
}
static void MirrorSelectionFeedbackSnapshot(YTMirrorNativeRow *row,id controller,NSString *stage){
    static NSUInteger samples;
    if(samples++>=180)return;
    @try {
        id raw=Get(controller,@"touchFeedbackView");
        Class cls=NSClassFromString(@"YTTouchFeedbackView");
        UIView *view=(cls && [raw isKindOfClass:cls] && [raw isKindOfClass:UIView.class])?raw:nil;
        id rawFill=Get(view,@"fillLayer");
        CALayer *fill=[rawFill isKindOfClass:CALayer.class]?rawFill:nil;
        CALayer *presentation=fill.presentationLayer;
        BOOL attached=view.superview && [view isDescendantOfView:row.cell];
        id gesture=MirrorReadObjectIvar(controller,"_gestureRecognizer");
        MirrorMenuLogEvent([NSString stringWithFormat:@"SELECTION %@ controller=%@ view=%@ attached=%d parent=%@ bounds=%@ hidden=%d alpha=%.2f fill=%@ fillHidden=%d fillOpacity=%.2f fillPresentation=%.2f gesture=%ld",
            stage,MirrorMenuClass(controller),MirrorMenuClass(view),attached,MirrorMenuClass(view.superview),
            NSStringFromCGRect(view.bounds),view.hidden,view.alpha,MirrorMenuClass(fill),
            fill.hidden,fill?fill.opacity:-1,presentation?presentation.opacity:-1,
            [gesture isKindOfClass:UIGestureRecognizer.class]?(long)((UIGestureRecognizer *)gesture).state:-1L]);
    } @catch(__unused NSException *error){MirrorMenuLogEvent(@"SELECTION snapshot exception");}
}
static void MirrorSelectionRestoreRowFeedback(YTMirrorNativeRow *row){
    if(!row.selectionFeedbackAttempted)return;
    id controller=row.selectionFeedbackController;
    BOOL owned=row.selectionFeedbackOwned;
    CALayer *fill=row.selectionFeedbackFill;
    float nativeOpacity=row.selectionFeedbackNativeOpacity;
    row.selectionFeedbackFill=nil;
    // Clear ownership before native calls, including any synchronous relayout.
    row.selectionFeedbackGeneration++;
    row.selectionFeedbackOwned=NO;row.selectionFeedbackAttempted=NO;row.selectionFeedbackController=nil;
    if(!owned || !controller || controller!=MirrorSelectionFeedbackController(row)){
        MirrorSelectionSetFillOpacity(fill,nativeOpacity);
        return;
    }
    @try{
        ((void(*)(id,SEL))objc_msgSend)(controller,NSSelectorFromString(@"hideTouchFeedbackView"));

    } @catch(__unused NSException *error){
        MirrorMenuLogEvent(@"SELECTION native hide exception");
    } @finally{
        // Restore the exact native fill value on every exit path, before
        // the host gesture can be re-enabled or the grid detached.
        MirrorSelectionSetFillOpacity(fill,nativeOpacity);
    }
    // The native hide leaves alpha at zero. Once the view is hidden, restore
    // the normal alpha so the next ordinary host touch can show it again.
    UIView *view=MirrorSelectionAttachedFeedback(row,controller);
    if(view && view.hidden && view.alpha<.01){
        [UIView performWithoutAnimation:^{view.alpha=1.0;}];
        MirrorMenuLogEvent(@"SELECTION restored hidden feedback alpha for host touch");
    }
    MirrorSelectionFeedbackSnapshot(row,controller,@"after native hide and full restore");
}
static void MirrorSelectionShowRowFeedback(YTMirrorNativeRow *row){
    if(row.selectionFeedbackAttempted || !row.grid.window || !MirrorGridIsCurrent(row))return;
    id controller=MirrorSelectionFeedbackController(row);
    row.selectionFeedbackAttempted=YES;row.selectionFeedbackController=controller;
    NSUInteger generation=++row.selectionFeedbackGeneration;
    if(!controller){MirrorMenuLogEvent(@"SELECTION native controller unavailable");return;}
    MirrorSelectionFeedbackSnapshot(row,controller,@"before native trigger");
    @try{
        // Mark first to guard against reentrant layout. No touch gesture is simulated.
        row.selectionFeedbackOwned=YES;
        ((void(*)(id,SEL))objc_msgSend)(controller,NSSelectorFromString(@"triggerTouchBegan"));
    } @catch(__unused NSException *error){MirrorMenuLogEvent(@"SELECTION native trigger exception");}
    MirrorSelectionFeedbackSnapshot(row,controller,@"after native trigger");
    if(row.selectionFeedbackGeneration==generation && row.selectionFeedbackOwned &&
       MirrorGridIsCurrent(row)){
        YTMirrorSearchState *state=MirrorSelectionState(row.settings);
        if(state.selecting && [state.selectedIDs containsObject:row.videoID]){
            UIView *view=MirrorSelectionAttachedFeedback(row,controller);
            if(view && !view.hidden && view.alpha<.01){
                // The native hide zeroes alpha; native trigger only unhides.
                view.alpha=1.0;
                MirrorMenuLogEvent(@"SELECTION repaired transparent native feedback");
            }
            MirrorSelectionApplyStrength(row,YES);
            MirrorSelectionFeedbackSnapshot(row,controller,@"after selection appearance");
        }
    }
    // Read-only one-shot samples: never keep the view alive or force it visible.
    __weak YTMirrorNativeRow *weakRow=row;
    for(NSNumber *delay in @[@0.35,@1.2]){
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(delay.doubleValue*NSEC_PER_SEC)),dispatch_get_main_queue(),^{
            YTMirrorNativeRow *current=weakRow;
            if(!current || current.selectionFeedbackGeneration!=generation ||
               !current.selectionFeedbackOwned || !MirrorGridIsCurrent(current) ||
               !current.grid.window)return;
            YTMirrorSearchState *state=MirrorSelectionState(current.settings);
            if(!state.selecting || ![state.selectedIDs containsObject:current.videoID])return;
            MirrorSelectionFeedbackSnapshot(current,current.selectionFeedbackController,
                [NSString stringWithFormat:@"%.2fs after native trigger",delay.doubleValue]);
        });
    }
}
static void MirrorSelectionRow(YTMirrorNativeRow *row){
    YTMirrorSearchState *state=MirrorSelectionState(row.settings);UIView *container=row.grid.superview;
    if(!container)return;
    if(!state.selecting || !MirrorGridIsCurrent(row)){
        if(row.selectionOverlay){
            [row.selectionOverlay removeFromSuperview];row.selectionOverlay=nil;
            MirrorSelectionRestoreRowFeedback(row);
            if(row.selectionFeedbackGesture)row.selectionFeedbackGesture.enabled=row.selectionFeedbackWasEnabled;
            row.selectionFeedbackGesture=nil;row.grid.userInteractionEnabled=YES;
        }
        return;
    }
    row.grid.userInteractionEnabled=NO;
    if(!CGRectEqualToRect(row.grid.frame,container.bounds))row.grid.frame=container.bounds;
    if(!row.selectionOverlay){
        row.selectionOverlay=[UIButton buttonWithType:UIButtonTypeCustom];row.selectionOverlay.backgroundColor=UIColor.clearColor;
        [row.selectionOverlay addTarget:row action:@selector(selectTapped:) forControlEvents:UIControlEventTouchUpInside];
        [container addSubview:row.selectionOverlay];
        id feedback=MirrorReadObjectIvar(row.cell,"_touchFeedbackController");id gesture=MirrorReadObjectIvar(feedback,"_gestureRecognizer");
        Class cls=NSClassFromString(@"YTTouchFeedbackGestureRecognizer");
        if(cls && [gesture isKindOfClass:cls] && [gesture isKindOfClass:UIGestureRecognizer.class]){
            row.selectionFeedbackGesture=gesture;row.selectionFeedbackWasEnabled=row.selectionFeedbackGesture.enabled;row.selectionFeedbackGesture.enabled=NO;
        }
    }
    BOOL checked=[state.selectedIDs containsObject:row.videoID];
    if(checked)MirrorSelectionShowRowFeedback(row);
    else MirrorSelectionRestoreRowFeedback(row);
    if(!MirrorGridIsCurrent(row) || !row.selectionOverlay || row.selectionOverlay.superview!=container)return;
    row.selectionOverlay.frame=container.bounds;
    row.selectionOverlay.accessibilityLabel=MirrorRecords()[row.videoID][@"title"] ?: @"\u89c6\u9891";
    row.selectionOverlay.accessibilityTraits=UIAccessibilityTraitButton|(checked?UIAccessibilityTraitSelected:0);
    [container bringSubviewToFront:row.selectionOverlay];
}
static void MirrorSelectionRefresh(YTMirrorSearchState *state) {
    for (UIView *cell in MirrorGridVisibleCells.allObjects) {
        YTMirrorNativeRow *row=objc_getAssociatedObject(cell,&MirrorGridCellKey);
        if (row.settings==state.settings) MirrorSelectionRow(row);
    }
    MirrorSelectionUpdateBar(state);
}
static void MirrorSelectionToggleRow(YTMirrorNativeRow *row) {
    YTMirrorSearchState *state=MirrorSelectionState(row.settings);
    if (!state.selecting || !MirrorGridIsCurrent(row) || ![MirrorSelectionVisibleIDs(state) containsObject:row.videoID]) return;
    if ([state.selectedIDs containsObject:row.videoID]) [state.selectedIDs removeObject:row.videoID];
    else [state.selectedIDs addObject:row.videoID];
    MirrorSelectionRefresh(state);
}
static void MirrorSelectionReconcile(YTMirrorSearchState *state) {
    if (state.selecting) [state.selectedIDs intersectSet:MirrorSelectionVisibleIDs(state)];
    MirrorSelectionRefresh(state);
}
static void MirrorSelectionEnd(YTMirrorSearchState *state) {
    state.selecting=NO; [state.selectedIDs removeAllObjects];
    MirrorSelectionRefresh(state);
}
static char MirrorSwipeScrollTargetKey;
static void MirrorSelectionDetach(YTMirrorSearchState *state) {
    MirrorSelectionEnd(state);
    id actions=objc_getAssociatedObject(state,&MirrorSwipeScrollTargetKey);
    if (actions) [state.list.panGestureRecognizer removeTarget:actions action:@selector(dismissSwipeOnScroll:)];
    objc_setAssociatedObject(state,&MirrorSwipeScrollTargetKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    [state.swipeDismissTap.view removeGestureRecognizer:state.swipeDismissTap]; state.swipeDismissTap=nil;
    [state.operationBar removeFromSuperview];
    [state.tuningPanel removeFromSuperview];state.tuningPanel=nil;
}
static void MirrorSelectionConfirm(YTMirrorSearchState *state) {
    if (!state.selecting || state.busy || !MirrorSearchSection(state.settings,NULL)) return;
    NSMutableSet *visibleSelection=[state.selectedIDs mutableCopy];
    [visibleSelection intersectSet:MirrorSelectionVisibleIDs(state)];
    NSArray<NSString *> *ids=visibleSelection.allObjects;
    if (!ids.count) return;
    NSMutableDictionary *tokens=[NSMutableDictionary dictionary];
    for (NSString *vid in ids) tokens[vid]=MirrorRecords()[vid][@"token"] ?: NSNull.null;
    UIViewController *owner=state.settings;
    while (owner.parentViewController && ![owner.parentViewController isKindOfClass:UINavigationController.class])
        owner=owner.parentViewController;
    if (!owner.viewIfLoaded.window || owner.presentedViewController) return;
    [state.field resignFirstResponder];
    UIAlertController *alert=[UIAlertController alertControllerWithTitle:@"清除所选镜像记忆？"
        message:[NSString stringWithFormat:@"将清除 %lu 个视频的镜像记忆。",(unsigned long)ids.count]
        preferredStyle:UIAlertControllerStyleAlert];
    [alert addAction:[UIAlertAction actionWithTitle:@"取消" style:UIAlertActionStyleCancel handler:nil]];
    __weak YTMirrorSearchState *weak=state;
    [alert addAction:[UIAlertAction actionWithTitle:@"清除" style:UIAlertActionStyleDestructive handler:^(__unused UIAlertAction *action) {
        YTMirrorSearchState *s=weak;
        if (!s || s!=MirrorSelectionState(s.settings) || !s.selecting || !MirrorSearchSection(s.settings,NULL)) return;
        NSMutableArray *valid=[NSMutableArray array];
        for (NSString *vid in ids) {
            id token=MirrorRecords()[vid][@"token"] ?: NSNull.null;
            if (IsVideoRemembered(vid) && [token isEqual:tokens[vid]]) [valid addObject:vid];
        }
        if (!valid.count) return;
        // Same local persistence path as single removal; do not touch mirror state.
        MirrorGridDeleting=YES;
        @try { MirrorForget(valid);  }
        @finally { MirrorGridDeleting=NO; }
        s.forceRefresh=YES;
        [s applyQuery];
        for (NSString *key in MirrorGridItemIDs.allKeys.copy)
            if ([valid containsObject:MirrorGridItemIDs[key]]) {
                [MirrorNativeCoverIDs removeObjectForKey:key];
                [MirrorGridItemIDs removeObjectForKey:key];
            }
        for (NSString *vid in valid) {
            id token=tokens[vid];
            if ([token isKindOfClass:NSString.class]) {
                [MirrorNativeCoverCache removeObjectForKey:token];
                [MirrorNativeCoverAttempts removeObject:token];
            }
        }
        [MirrorGridHeightCache removeAllObjects];
        MirrorSelectionEnd(s);
        if (s.forceRefresh) { MirrorReloadNativeMemory(s.settings); s.forceRefresh=NO; }
    }]];
    [owner presentViewController:alert animated:YES completion:nil];
}
@interface YTMirrorSelectionActions : NSObject <UIGestureRecognizerDelegate>
@property(nonatomic,weak) YTMirrorSearchState *state;
- (void)selectPressed:(id)sender;
- (void)clearPressed:(id)sender;
- (void)dismissSwipeTapped:(UITapGestureRecognizer *)gesture;
- (void)dismissSwipeOnScroll:(UIPanGestureRecognizer *)pan;
@end
@implementation YTMirrorSelectionActions
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)gesture shouldReceiveTouch:(UITouch *)touch {
    YTMirrorSearchState *s=self.state;
    if (gesture!=s.swipeDismissTap || s.selecting || !s.operationBar.superview) return NO;
    NSArray<YTMirrorNativeRow *> *rows=MirrorExpandedMemoryRows(s);
    if (!rows.count) return NO;
    BOOL startedOnExpanded=NO;
    for (YTMirrorNativeRow *row in rows) {
        if (MirrorTouchInClearAction(row,touch)) return NO;
        if (row.cell && (touch.view==row.cell || [touch.view isDescendantOfView:row.cell] ||
            CGRectContainsPoint(row.cell.bounds,[touch locationInView:row.cell]))) startedOnExpanded=YES;
    }
    if (touch.view==s.list || [touch.view isDescendantOfView:s.list]) {
        // The host consumes the first touch while its list pan is disabled.
        // Finish only that native dismissal for touches outside the expanded card.
        // Defer to the next main-queue turn so the host completes touch admission;
        // no timer, recognizer, scroll permission or offset is changed.
        if (!startedOnExpanded && !s.list.panGestureRecognizer.enabled) {
            __weak YTMirrorSearchState *weakState=s;
            dispatch_async(dispatch_get_main_queue(), ^{
                YTMirrorSearchState *current=weakState;
                if (!current || current.selecting || current!=MirrorSelectionState(current.settings)) return;
                MirrorCloseMemorySwipes(current,@"outside first touch");
            });
        }
    }
    // The floating Select control closes the rows itself before enabling selection.
    if (touch.view==s.selectionButton || [touch.view isDescendantOfView:s.selectionButton]) return NO;
    return YES;
}
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)gesture shouldRecognizeSimultaneouslyWithGestureRecognizer:(UIGestureRecognizer *)other {
    return gesture==self.state.swipeDismissTap || other==self.state.swipeDismissTap;
}
- (void)dismissSwipeTapped:(UITapGestureRecognizer *)gesture {
    YTMirrorSearchState *s=self.state;
    if (gesture!=s.swipeDismissTap || gesture.state!=UIGestureRecognizerStateRecognized || s.selecting) return;
    MirrorCloseMemorySwipes(s,@"tap");
}
// Observe the collection's existing scroll pan; no additional recognizer,
// content offset mutation, cancellation, or custom closing animation.
- (void)dismissSwipeOnScroll:(UIPanGestureRecognizer *)pan {
    YTMirrorSearchState *s=self.state;
    if (!s || pan!=s.list.panGestureRecognizer || s.selecting) return;
    if (pan.state==UIGestureRecognizerStateBegan) {
        s.didCloseOnVerticalPan=NO;
    }
    if (pan.state==UIGestureRecognizerStateEnded || pan.state==UIGestureRecognizerStateCancelled ||
        pan.state==UIGestureRecognizerStateFailed) { s.didCloseOnVerticalPan=NO; return; }
    if (s.didCloseOnVerticalPan || (pan.state!=UIGestureRecognizerStateBegan && pan.state!=UIGestureRecognizerStateChanged)) return;
    CGPoint t=[pan translationInView:s.list];
    CGPoint v=[pan velocityInView:s.list];
    if (!(fabs(t.y)>fabs(t.x) && fabs(t.y)>=3) && !(fabs(v.y)>fabs(v.x) && fabs(v.y)>30)) return;
    // If the native option has already closed everything, this is a no-op.
    if (!MirrorExpandedMemoryRows(s).count) return;
    s.didCloseOnVerticalPan=YES;
    MirrorCloseMemorySwipes(s,@"vertical scroll");
}
- (void)selectPressed:(id)sender {
    YTMirrorSearchState *s=self.state;
    if (s!=MirrorSelectionState(s.settings) || s.busy || !MirrorSearchSection(s.settings,NULL)) return;
    if (sender!=s.selectionButton) return;
    if (s.selecting) { MirrorSelectionEnd(s); return; }
    MirrorCloseMemorySwipes(s,@"selection");
    s.selecting=YES; s.selectedIDs=[NSMutableSet set];
    [s.field resignFirstResponder];
    MirrorSelectionRefresh(s);
}

- (void)clearPressed:(id)sender { MirrorSelectionConfirm(self.state); }
@end
static char MirrorSelectionActionsKey, MirrorSelectionFullHitKey;
// Scope expanded hit bounds to the two developer-owned native buttons only.
static void MirrorSelectionInstallFullHit(UIButton *button){
    Class cls=[button class];if(cls==UIButton.class)return;
    static NSMutableSet<NSString *> *done;if(!done)done=[NSMutableSet set];
    NSString *name=NSStringFromClass(cls);
    objc_setAssociatedObject(button,&MirrorSelectionFullHitKey,@YES,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    if([done containsObject:name])return;
    SEL sel=@selector(pointInside:withEvent:);Method m=class_getInstanceMethod(cls,sel);
    if(!m || method_getNumberOfArguments(m)!=4)return;
    char *ret=method_copyReturnType(m),*arg=method_copyArgumentType(m,2),*event=method_copyArgumentType(m,3);
    BOOL valid=ret && (ret[0]=='B'||ret[0]=='c') && arg && !strcmp(arg,@encode(CGPoint)) && event && event[0]=='@';
    free(ret);free(arg);free(event);if(!valid)return;
    IMP original=method_getImplementation(m);
    IMP hook=imp_implementationWithBlock(^BOOL(UIButton *b,CGPoint point,UIEvent *event){
        if(objc_getAssociatedObject(b,&MirrorSelectionFullHitKey))return CGRectContainsPoint(b.bounds,point);
        return ((BOOL(*)(id,SEL,CGPoint,id))original)(b,sel,point,event);
    });
    InstallHook(cls,sel,m,hook);[done addObject:name];
}
static UIButton *MirrorSelectionButton(YTMirrorSearchState *state,NSString *title,NSString *action,id target) {
    Class cls=NSClassFromString(@"YTQTMButton");
    UIButton *button=nil;
    SEL factory=NSSelectorFromString(@"textButton");
    @try { if (MirrorMethodSignature(cls,factory,2,'@')) {
        id candidate=((id (*)(id,SEL))objc_msgSend)(cls,factory);
        if ([candidate isKindOfClass:UIButton.class]) button=candidate;
    } } @catch (__unused NSException *error) {}
    if (!button) button=[UIButton buttonWithType:UIButtonTypeSystem];
    [button setTitle:title forState:UIControlStateNormal];
    button.contentHorizontalAlignment=UIControlContentHorizontalAlignmentCenter;
    button.contentVerticalAlignment=UIControlContentVerticalAlignmentCenter;
    if (button.titleLabel.font) button.titleLabel.font=[button.titleLabel.font fontWithSize:MirrorLayoutValues[MLFont]];
    UIColor *tint=[action isEqual:@"clearPressed:"]?UIColor.systemRedColor:UIColor.systemBlueColor;
    [button setTitleColor:tint forState:UIControlStateNormal];
    [button setTitleColor:UIColor.tertiaryLabelColor forState:UIControlStateDisabled];
    [button addTarget:target action:NSSelectorFromString(action) forControlEvents:UIControlEventTouchUpInside];
    MirrorSelectionInstallFullHit(button);
    return button;
}
static void MirrorSelectionLayout(YTMirrorSearchState *state,UIView *container,CGRect frame) {
    if (!state.operationBar) {
        YTMirrorSelectionActions *actions=[YTMirrorSelectionActions new]; actions.state=state;
        objc_setAssociatedObject(state,&MirrorSelectionActionsKey,actions,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        state.selectionButton=MirrorSelectionButton(state,@"选择",@"selectPressed:",actions);
        state.clearButton=MirrorSelectionButton(state,@"清除 0",@"clearPressed:",actions);

        MirrorConfigureToggle(state.selectionButton);
        UIView *bar=[[YTMirrorFloatingSelectionBar alloc] initWithFrame:frame];
        bar.backgroundColor=UIColor.clearColor;
        bar.clipsToBounds=NO;
        [bar addSubview:state.selectionButton];
        [bar addSubview:state.clearButton];
        [container addSubview:bar]; state.operationBar=bar;
        UITapGestureRecognizer *dismissTap=[[UITapGestureRecognizer alloc] initWithTarget:actions action:@selector(dismissSwipeTapped:)];
        dismissTap.delegate=actions; dismissTap.cancelsTouchesInView=NO;
        dismissTap.delaysTouchesBegan=NO; dismissTap.delaysTouchesEnded=NO;
        [container addGestureRecognizer:dismissTap]; state.swipeDismissTap=dismissTap;
        [state.list.panGestureRecognizer addTarget:actions action:@selector(dismissSwipeOnScroll:)];
        objc_setAssociatedObject(state,&MirrorSwipeScrollTargetKey,actions,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    state.operationBar.hidden=NO;
    if (!CGRectEqualToRect(state.operationBar.frame,frame)) state.operationBar.frame=frame;
    if ([container.subviews indexOfObjectIdenticalTo:state.operationBar]<[container.subviews indexOfObjectIdenticalTo:state.list])
        [container bringSubviewToFront:state.operationBar];
    MirrorSelectionUpdateBar(state);
}

static NSArray<NSString *> *MirrorLayoutNames(void){
    return @[@"\u5de6\u53f3\u8fb9\u8ddd",@"\u5e95\u90e8\u8ddd\u79bb",@"\u5782\u76f4\u95f4\u8ddd",
             @"\u6309\u94ae\u5bbd\u5ea6",@"\u6309\u94ae\u9ad8\u5ea6",@"\u5b57\u53f7",@"\u56fe\u6807\u5c3a\u5bf8",@"\u9ad8\u4eae\u5f3a\u5ea6"];
}
static BOOL MirrorLayoutIsWidth(NSUInteger i){return i==MLWidth;}
static CGFloat MirrorLayoutMin(NSUInteger i){
    if(i==MLFeedback)return 10; if(i==MLHeight)return 44;
    if(i==MLFont || i==MLIcon)return 12;return 0;
}
static CGFloat MirrorLayoutMax(NSUInteger i){
    if(i==MLFeedback)return 60; if(i==MLWidth)return 600;
    if(i==MLHeight)return 100;
    if(i==MLFont)return 26;if(i==MLIcon)return 36;
    if(i==MLBottom)return 160;return 100;
}
static void MirrorLayoutPlacePanel(YTMirrorSearchState *state,UIView *container){
    UIView *panel=state.tuningPanel;
    if(!panel || panel.hidden || state.box.hidden)return;
    CGRect box=state.box.frame;
    CGFloat w=MIN(420,CGRectGetWidth(box)-20);
    CGRect frame=CGRectMake(CGRectGetMidX(box)-w/2,CGRectGetMaxY(box)+6,w,108);
    if(panel.superview!=container)[container addSubview:panel];
    if(!CGRectEqualToRect(panel.frame,frame))panel.frame=frame;
    [container bringSubviewToFront:panel];
}
static void MirrorLayoutLogSnapshot(void){
    YTMirrorSearchState *state=MirrorSelectionState(MirrorGridSettings);
    NSMutableString *line=[NSMutableString stringWithString:@"LAYOUT PARAMS"];
    for(NSUInteger i=0;i<MLCount;i++){
        [line appendFormat:@" %@=%.0f%@",MirrorLayoutNames()[i],MirrorLayoutValues[i],i==MLFeedback?@"%":@""];
    }
    [line appendFormat:@" selecting=%d button=%@ clear=%@ clearHidden=%d",state.selecting,
      NSStringFromCGRect(state.selectionButton.window?[state.selectionButton convertRect:state.selectionButton.bounds toView:state.selectionButton.window]:CGRectZero),
      NSStringFromCGRect(state.clearButton.window?[state.clearButton convertRect:state.clearButton.bounds toView:state.clearButton.window]:CGRectZero),state.clearButton.hidden];
    if(MirrorMenuLog)[MirrorMenuLog appendFormat:@"%@\n",line]; else MirrorMenuLogEvent(line);
}
@interface YTMirrorLayoutTuner : NSObject
@property(nonatomic,weak) YTMirrorSearchState *state;
@property(nonatomic,strong) UIButton *parameterButton;
@property(nonatomic,strong) UILabel *valueLabel;
@property(nonatomic,strong) UISlider *slider;
@property(nonatomic) NSUInteger parameter;
- (void)toggle:(UILongPressGestureRecognizer *)gesture;
@end
@implementation YTMirrorLayoutTuner
- (void)updateControls{
    NSUInteger i=self.parameter;CGFloat value=MirrorLayoutValues[i];
    [self.parameterButton setTitle:MirrorLayoutNames()[i] forState:UIControlStateNormal];
    self.slider.minimumValue=MirrorLayoutMin(i);self.slider.maximumValue=MirrorLayoutMax(i);self.slider.value=value;
    self.valueLabel.text=i==MLFeedback?[NSString stringWithFormat:@"%.0f%%",value]:
        (MirrorLayoutIsWidth(i)&&value==0?@"Auto":[NSString stringWithFormat:@"%.0f pt",value]);
}
- (void)apply:(CGFloat)value{
    NSUInteger i=self.parameter;
    value=round(MirrorButtonClamp(value,MirrorLayoutMin(i),MirrorLayoutMax(i)));
    if(MirrorLayoutIsWidth(i) && value>0 && value<44)value=44;
    MirrorLayoutValues[i]=value;[self updateControls];
    YTMirrorSearchState *s=self.state;
    if(s && s==MirrorSelectionState(s.settings) && s.hasFrame && s.list.superview){
        if(i==MLFeedback){MirrorSelectionTuneStrength(s);return;}
        MirrorSearchPlace(s,s.list.superview,s.baseFrame);
        MirrorSelectionUpdateBar(s);
    }
}
- (void)sliderChanged:(UISlider *)sender{[self apply:sender.value];}
- (void)minus:(UIButton *)sender{
    CGFloat v=MirrorLayoutValues[self.parameter];
    [self apply:(MirrorLayoutIsWidth(self.parameter)&&v<=44)?0:v-1];
}
- (void)plus:(UIButton *)sender{[self apply:MirrorLayoutValues[self.parameter]+1];}
- (void)reset:(UIButton *)sender{
    for(NSUInteger i=0;i<MLCount;i++)MirrorLayoutValues[i]=MirrorLayoutDefaults[i];
    [self apply:MirrorLayoutValues[self.parameter]];
    YTMirrorSearchState *s=self.state;
    if(s && s==MirrorSelectionState(s.settings) && s.hasFrame && s.list.superview){
        if(self.parameter==MLFeedback){MirrorSearchPlace(s,s.list.superview,s.baseFrame);MirrorSelectionUpdateBar(s);}
        else MirrorSelectionTuneStrength(s);
    }
}
- (void)done:(UIButton *)sender{MirrorLayoutLogSnapshot();self.state.tuningPanel.hidden=YES;}
- (UIButton *)button:(NSString *)title action:(SEL)action{
    UIButton *b=[UIButton buttonWithType:UIButtonTypeSystem];[b setTitle:title forState:UIControlStateNormal];
    if(action)[b addTarget:self action:action forControlEvents:UIControlEventTouchUpInside];return b;
}
- (void)toggle:(UILongPressGestureRecognizer *)gesture{
    if(gesture.state!=UIGestureRecognizerStateBegan)return;
    YTMirrorSearchState *s=MirrorSearchStateForBox(gesture.view);if(!s || !s.box.superview)return;
    self.state=s;
    if(s.tuningPanel){s.tuningPanel.hidden=!s.tuningPanel.hidden;if(!s.tuningPanel.hidden)MirrorLayoutPlacePanel(s,s.box.superview);else MirrorLayoutLogSnapshot();return;}
    UIView *panel=[UIView new];panel.backgroundColor=UIColor.secondarySystemBackgroundColor;panel.layer.cornerRadius=12;
    panel.clipsToBounds=YES;s.tuningPanel=panel;
    self.parameterButton=[self button:@"" action:NULL];self.parameterButton.showsMenuAsPrimaryAction=YES;
    NSMutableArray *actions=[NSMutableArray array];__weak YTMirrorLayoutTuner *weak=self;
    for(NSUInteger i=0;i<MLCount;i++){
        [actions addObject:[UIAction actionWithTitle:MirrorLayoutNames()[i] image:nil identifier:nil handler:^(__unused UIAction *a){weak.parameter=i;[weak updateControls];}]];
    }
    self.parameterButton.menu=[UIMenu menuWithTitle:@"\u5e03\u5c40\u53c2\u6570" children:actions];
    self.valueLabel=[UILabel new];self.valueLabel.font=[UIFont monospacedDigitSystemFontOfSize:15 weight:UIFontWeightMedium];self.valueLabel.textColor=UIColor.labelColor;self.valueLabel.textAlignment=NSTextAlignmentCenter;
    UIButton *reset=[self button:@"\u91cd\u7f6e" action:@selector(reset:)],*done=[self button:@"\u5b8c\u6210" action:@selector(done:)];
    UIStackView *top=[[UIStackView alloc] initWithArrangedSubviews:@[self.parameterButton,self.valueLabel,reset,done]];
    top.axis=UILayoutConstraintAxisHorizontal;top.distribution=UIStackViewDistributionFillEqually;
    self.slider=[UISlider new];self.slider.continuous=YES;[self.slider addTarget:self action:@selector(sliderChanged:) forControlEvents:UIControlEventValueChanged];
    UIButton *minus=[self button:@"−" action:@selector(minus:)],*plus=[self button:@"+" action:@selector(plus:)];
    [minus.widthAnchor constraintEqualToConstant:44].active=YES;[plus.widthAnchor constraintEqualToConstant:44].active=YES;
    UIStackView *bottom=[[UIStackView alloc] initWithArrangedSubviews:@[minus,self.slider,plus]];bottom.axis=UILayoutConstraintAxisHorizontal;bottom.alignment=UIStackViewAlignmentCenter;bottom.spacing=4;
    UIStackView *stack=[[UIStackView alloc] initWithArrangedSubviews:@[top,bottom]];stack.axis=UILayoutConstraintAxisVertical;stack.distribution=UIStackViewDistributionFillEqually;stack.translatesAutoresizingMaskIntoConstraints=NO;
    [panel addSubview:stack];
    [NSLayoutConstraint activateConstraints:@[[stack.topAnchor constraintEqualToAnchor:panel.topAnchor constant:5],[stack.bottomAnchor constraintEqualToAnchor:panel.bottomAnchor constant:-5],[stack.leadingAnchor constraintEqualToAnchor:panel.leadingAnchor constant:8],[stack.trailingAnchor constraintEqualToAnchor:panel.trailingAnchor constant:-8]]];
    [self updateControls];MirrorLayoutPlacePanel(s,s.box.superview);
}
@end
static char MirrorLayoutTuningKey;
static void MirrorLayoutAttachTuning(UIView *box){
    if(!box || objc_getAssociatedObject(box,&MirrorLayoutTuningKey))return;
    YTMirrorLayoutTuner *tuner=[YTMirrorLayoutTuner new];
    UILongPressGestureRecognizer *press=[[UILongPressGestureRecognizer alloc] initWithTarget:tuner action:@selector(toggle:)];
    press.numberOfTouchesRequired=2;press.minimumPressDuration=.65;
    [box addGestureRecognizer:press];objc_setAssociatedObject(box,&MirrorLayoutTuningKey,tuner,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}