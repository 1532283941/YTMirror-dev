// Development-only, read-only switch discovery. No animation asset, protobuf payload,
// arbitrary user text or native command contents are copied or exported.
static NSMutableSet<NSString *> *MirrorMenuSwitchElementsSeen;

static BOOL MirrorMenuSwitchIsElement(id value) {
    Class cls=NSClassFromString(@"ELMElement");
    return value && cls && [value isKindOfClass:cls];
}
static void MirrorMenuSwitchInspectElement(id element,NSString *origin) {
    if(!MirrorMenuSwitchIsElement(element)) return;
    if(!MirrorMenuSwitchElementsSeen) MirrorMenuSwitchElementsSeen=[NSMutableSet set];
    NSString *key=[NSString stringWithFormat:@"%p",(__bridge void *)element];
    if([MirrorMenuSwitchElementsSeen containsObject:key] || MirrorMenuSwitchElementsSeen.count>=14) return;
    [MirrorMenuSwitchElementsSeen addObject:key];
    MirrorMenuProbeAppend([NSString stringWithFormat:@"DECODED ELEMENT origin=%@ class=%@ #%@",
        origin,MirrorMenuProbeClass(element),key]);
    MirrorMenuProbeDescribeClass([element class]);
    // Previous captures returned empty protoText; inspect topology instead.
// Inspect topology separately from the textual summary; never export raw values.
    NSMutableArray *queue=[NSMutableArray arrayWithObject:element];
    NSMutableArray<NSNumber *> *levels=[NSMutableArray arrayWithObject:@0];
    NSHashTable *seen=[NSHashTable hashTableWithOptions:NSPointerFunctionsObjectPointerPersonality];
    NSUInteger nodes=0;
    while(queue.count && nodes<16) {
        id current=queue.firstObject;[queue removeObjectAtIndex:0];
        NSUInteger depth=levels.firstObject.unsignedIntegerValue;[levels removeObjectAtIndex:0];
        if([seen containsObject:current]) continue;
        [seen addObject:current];nodes++;
        id children=MirrorMenuTestGet(current,@"childElements");
        NSUInteger count=[children isKindOfClass:NSArray.class]?[children count]:0;
        MirrorMenuProbeAppend([NSString stringWithFormat:@"  ELEMENT NODE depth=%lu class=%@ children=%lu",
            (unsigned long)depth,MirrorMenuProbeClass(current),(unsigned long)count]);
        if(depth<4 && [children isKindOfClass:NSArray.class]) {
            for(id child in (NSArray *)children) {
                if(queue.count>=16 || !MirrorMenuSwitchIsElement(child)) continue;
                [queue addObject:child];[levels addObject:@(depth+1)];
            }
        }
    }
}
static void MirrorMenuSwitchGraph(id root,NSString *origin,NSUInteger depth,NSHashTable *seen) {
    if(!root || depth>4 || seen.count>=24 || [seen containsObject:root]) return;
    [seen addObject:root];
    MirrorMenuDeepTrack(root,origin);
    if(MirrorMenuSwitchIsElement(root)) {
        MirrorMenuSwitchInspectElement(root,origin);return;
    }
    NSString *className=MirrorMenuProbeClass(root);
    if(![className hasPrefix:@"ELM"] && ![className hasPrefix:@"YTELM"]) return;
    MirrorMenuProbeDescribeClass([root class]);
    for(NSString *name in @[@"_element",@"_rootElement",@"_component",@"_rootComponent",@"_elementsController",
        @"_rootController",@"_controller",@"_rootNode",@"_materializedElement",@"_elementModel",@"_viewModel",@"_model",@"_context"]) {
        id child=MirrorMenuTestRead(root,name.UTF8String);
        if(!child) continue;
        MirrorMenuProbeAppend([NSString stringWithFormat:@"  DECODED LINK %@.%@ -> %@ #%p",
            className,name,MirrorMenuProbeClass(child),(__bridge void *)child]);
        if(![name isEqualToString:@"_context"])
            MirrorMenuSwitchGraph(child,origin,depth+1,seen);
    }
}
static void MirrorMenuSwitchInspectView(UIView *view,NSString *origin) {
    if(!view) return;
    MirrorMenuProbeAppend([NSString stringWithFormat:@"ELEMENT VIEW origin=%@ class=%@ #%p",
        origin,MirrorMenuProbeClass(view),(__bridge void *)view]);
    NSHashTable *seen=[NSHashTable hashTableWithOptions:NSPointerFunctionsObjectPointerPersonality];
    MirrorMenuSwitchGraph(view,origin,0,seen);
}
static BOOL MirrorMenuSwitchDouble(id object,NSString *name,double *value) {
    SEL sel=NSSelectorFromString(name);
    Method m=object?class_getInstanceMethod([object class],sel):NULL;
    if(!MirrorMenuTestMethodMatches(m,'d',"")) return NO;
    *value=((double(*)(id,SEL))objc_msgSend)(object,sel);
    return YES;
}
static void MirrorMenuSwitchAnimation(UIView *view,NSUInteger row) {
    double progress=0,duration=0;
    long long playing=0;
    BOOL p=MirrorMenuSwitchDouble(view,@"animationProgress",&progress);
    BOOL d=MirrorMenuSwitchDouble(view,@"animationDuration",&duration);
    BOOL a=MirrorMenuTestScalar(view,@"isAnimationPlaying",&playing);
    MirrorMenuProbeAppend([NSString stringWithFormat:@"SWITCH VISUAL row=%lu class=%@ frame=%@ progress=%@ duration=%@ playing=%@",
        (unsigned long)row,MirrorMenuProbeClass(view),NSStringFromCGRect(view.bounds),
        p?@(progress):@"?",d?@(duration):@"?",a?@(playing):@"?"]);
    MirrorMenuProbeDescribeClass([view class]);
    // The actual host animation object may be reusable. Record its type only.
    for(NSString *name in @[@"_lottieView",@"_animation",@"_composition",@"_animationView"]) {
        id child=MirrorMenuTestRead(view,name.UTF8String);
        if(child) {
            MirrorMenuProbeAppend([NSString stringWithFormat:@"  VISUAL LINK %@ -> %@",name,MirrorMenuProbeClass(child)]);
            MirrorMenuProbeDescribeClass([child class]);
        }
    }
}
static BOOL MirrorMenuSwitchRow(UIView *view) {
    NSString *name=MirrorMenuProbeClass(view);
    return [@[@"YTMenuItemElementsMDCButton",@"YTMenuItemMDCButton",@"GOODialogActionMDCButton"] containsObject:name];
}
static void MirrorMenuSwitchSnapshot(UIView *dialog) {
    if(!dialog) return;
    NSMutableArray<UIView *> *stack=[NSMutableArray arrayWithObject:dialog];
    NSMutableArray<UIView *> *rows=[NSMutableArray array];
    NSUInteger scanned=0;
    while(stack.count && scanned++<500 && rows.count<24) {
        UIView *v=stack.lastObject;[stack removeLastObject];
        if(v.hidden || v.alpha<0.01)continue;
        if(MirrorMenuSwitchRow(v) && CGRectGetHeight(v.bounds)>1) {
            [rows addObject:v];continue;
        }
        [stack addObjectsFromArray:v.subviews];
    }
    [rows sortUsingComparator:^NSComparisonResult(UIView *a,UIView *b) {
        CGFloat y1=CGRectGetMinY([a convertRect:a.bounds toView:dialog]);
        CGFloat y2=CGRectGetMinY([b convertRect:b.bounds toView:dialog]);
        return y1<y2?NSOrderedAscending:(y1>y2?NSOrderedDescending:NSOrderedSame);
    }];
    MirrorMenuProbeAppend([NSString stringWithFormat:@"SWITCH TARGET rows=%lu",(unsigned long)rows.count]);
    NSUInteger index=0;
    for(UIView *row in rows) {
        NSUInteger position=++index;
        NSString *label=MirrorMenuProbeKnownLabel(row);
        MirrorMenuProbeAppend([NSString stringWithFormat:@"SWITCH ROW %lu class=%@ #%p frame=%@ knownLabel=%@",
            (unsigned long)position,MirrorMenuProbeClass(row),(__bridge void *)row,
            NSStringFromCGRect([row convertRect:row.bounds toView:dialog]),label]);
        @try {
            id view=MirrorMenuTestRead(row,"_elementView");
            if([view isKindOfClass:UIView.class]) MirrorMenuSwitchInspectView(view,[NSString stringWithFormat:@"visible row %lu",(unsigned long)position]);
            NSMutableArray<UIView *> *children=[NSMutableArray arrayWithArray:row.subviews];
            NSUInteger examined=0;BOOL containsSwitch=NO;
            while(children.count && examined++<90) {
                UIView *v=children.lastObject;[children removeLastObject];
                if(v.hidden || v.alpha<0.01) continue;
                NSString *name=MirrorMenuProbeClass(v);
                NSString *childLabel=MirrorMenuProbeKnownLabel(v);
                if(childLabel.length) MirrorMenuProbeAppend([NSString stringWithFormat:@"  SWITCH ROW LABEL %lu %@",(unsigned long)position,childLabel]);
                if(v!=view && ([name isEqualToString:@"ELMView"] || [name isEqualToString:@"YTELMView"]))
                    MirrorMenuSwitchInspectView(v,[NSString stringWithFormat:@"row %lu descendant",(unsigned long)position]);
                if([name isEqualToString:@"ELMAnimatedVectorViewObjC"] || [name isEqualToString:@"LOTAnimationView"])
                    {containsSwitch=YES;MirrorMenuSwitchAnimation(v,position);}
                else if([v isKindOfClass:UISwitch.class])
                    MirrorMenuProbeAppend([NSString stringWithFormat:@"SWITCH UIControl row=%lu class=%@ on=%d",(unsigned long)position,name,((UISwitch *)v).on]);
                [children addObjectsFromArray:v.subviews];
            }
            if(containsSwitch && [view isKindOfClass:UIView.class])MirrorMenuElementRouteNodes(view,position);
        } @catch(__unused NSException *error) {MirrorMenuProbeAppend(@"SWITCH row inspection interrupted");}
    }
}
static void MirrorMenuSwitchInspectAction(id action,NSString *origin) {
    id button=MirrorMenuTestRead(action,"_button");
    if(![MirrorMenuProbeClass(button) isEqualToString:@"YTMenuItemElementsMDCButton"])return;
    id view=MirrorMenuTestRead(button,"_elementView");
    if([view isKindOfClass:UIView.class]) MirrorMenuSwitchInspectView(view,origin);
}
static void MirrorMenuSwitchInventory(void) {
    if(!MirrorMenuSwitchElementsSeen)MirrorMenuSwitchElementsSeen=[NSMutableSet set];
    [MirrorMenuSwitchElementsSeen removeAllObjects];
}