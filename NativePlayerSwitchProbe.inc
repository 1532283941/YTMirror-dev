// Development-only, read-only switch discovery. No animation asset, protobuf payload,
// arbitrary user text or native command contents are copied or exported.
static NSMutableSet<NSString *> *MirrorMenuSwitchElementsSeen;

static BOOL MirrorMenuSwitchIdent(unichar c) {
    return (c>='a' && c<='z') || (c>='A' && c<='Z') ||
        (c>='0' && c<='9') || c=='_' || c=='.';
}
static BOOL MirrorMenuSwitchSpace(unichar c) {
    return c==' ' || c=='\t' || c=='\r' || c=='\n';
}
static NSString *MirrorMenuSwitchNormalized(NSString *name) {
    return [[name lowercaseString] stringByReplacingOccurrencesOfString:@"_" withString:@""];
}
static BOOL MirrorMenuSwitchProtoField(NSString *field) {
    NSString *n=MirrorMenuSwitchNormalized(field);
    if([n hasPrefix:@"."]) n=[n substringFromIndex:1];
    // Known structural field names only. Qualified extensions are recorded only
    // in the YouTube Elements namespace and with a relevant structural term.
    if([@[@"element",@"elements",@"childelements",@"children",@"container",@"component",
        @"template",@"templateuri",@"templateid",@"instance",@"style",@"stylesheet",
        @"layout",@"viewmodel",@"model",@"data",@"elementdata",@"customtype",@"type",
        @"animatedvector",@"animatedswitch",@"animatedswitchstate",@"switch",@"switchstate",
        @"toggle",@"togglebutton",@"togglebuttonmodel",@"togglestate",@"selected",@"isselected",
        @"istoggled",@"toggled",@"on",@"ison",@"enabled",@"isenabled",@"isvisible",@"visible",
        @"disableanimation",@"isdisabled",@"animation",@"animationprogress",@"animationduration",
        @"startframe",@"endframe",@"progress",@"command",@"commands",@"action",@"actions",
        @"clickcommand",@"tapcommand",@"accessibility",@"icon",@"text",@"identifier",@"context",
        @"selectiontext",@"isavailable",@"ishighlighted",@"state",@"button"] containsObject:n]) return YES;
    if(![n hasPrefix:@"youtube.elements."]) return NO;
    for(NSString *term in @[@"switch",@"toggle",@"animation",@"command",@"element",@"button",@"state",@"template"])
        if([n containsString:term]) return YES;
    return NO;
}
static BOOL MirrorMenuSwitchBooleanField(NSString *field) {
    NSString *n=MirrorMenuSwitchNormalized(field);
    return [@[@"selected",@"isselected",@"istoggled",@"toggled",@"on",@"ison",@"enabled",@"isenabled",
        @"isvisible",@"visible",@"disableanimation",@"isdisabled",@"isavailable",@"ishighlighted"] containsObject:n];
}
// protoText is inspected in memory only. Skip quoted values and export only a
// bounded allowlist of field names/counts and literal booleans of state fields.
static void MirrorMenuSwitchSummarizeProto(NSString *description) {
    if(![description isKindOfClass:NSString.class]) {
        MirrorMenuProbeAppend(@"ELEMENT protoText unavailable or non-string");return;
    }
    NSUInteger n=MIN(description.length,(NSUInteger)100000),i=0;
    NSMutableDictionary<NSString *,NSNumber *> *counts=[NSMutableDictionary dictionary];
    NSMutableDictionary<NSString *,NSNumber *> *states=[NSMutableDictionary dictionary];
    while(i<n) {
        unichar c=[description characterAtIndex:i];
        if(c=='"' || c=='\'') {
            unichar quote=c;i++;
            while(i<n) {
                unichar current=[description characterAtIndex:i++];
                if(current=='\\' && i<n) {i++;continue;}
                if(current==quote) break;
            }
            continue;
        }
        BOOL extension=c=='[';
        if(!extension && !MirrorMenuSwitchIdent(c)){i++;continue;}
        NSUInteger start=extension?++i:i;
        while(i<n && MirrorMenuSwitchIdent([description characterAtIndex:i])) i++;
        NSUInteger length=i-start;
        if(!length){if(i<n)i++;continue;}
        if(extension) {
            if(i>=n || [description characterAtIndex:i]!=']') continue;
            i++;
        }
        NSUInteger next=i;
        while(next<n && MirrorMenuSwitchSpace([description characterAtIndex:next])) next++;
        if(next>=n || length>96) continue;
        unichar delimiter=[description characterAtIndex:next];
        if(delimiter!=':' && delimiter!='{' && delimiter!='<') continue;
        NSString *field=[description substringWithRange:NSMakeRange(start,length)];
        if(!MirrorMenuSwitchProtoField(field)) continue;
        if(counts[field] || counts.count<70) counts[field]=@([counts[field] unsignedIntegerValue]+1);
        if(delimiter==':' && MirrorMenuSwitchBooleanField(field)) {
            NSUInteger valueStart=next+1;
            while(valueStart<n && MirrorMenuSwitchSpace([description characterAtIndex:valueStart])) valueStart++;
            NSUInteger end=valueStart;
            while(end<n && MirrorMenuSwitchIdent([description characterAtIndex:end]) && end-valueStart<6) end++;
            if(end>valueStart) {
                NSString *literal=[description substringWithRange:NSMakeRange(valueStart,end-valueStart)];
                if([@[@"true",@"false",@"0",@"1"] containsObject:literal]) {
                    NSString *key=[NSString stringWithFormat:@"%@=%@",field,literal];
                    if(states[key] || states.count<36) states[key]=@([states[key] unsignedIntegerValue]+1);
                }
            }
        }
    }
    MirrorMenuProbeAppend([NSString stringWithFormat:@"ELEMENT proto summary chars=%lu scanned=%lu structuralFields=%lu",
        (unsigned long)description.length,(unsigned long)n,(unsigned long)counts.count]);
    for(NSString *field in [counts.allKeys sortedArrayUsingSelector:@selector(compare:)])
        MirrorMenuProbeAppend([NSString stringWithFormat:@"  STRUCTURAL FIELD %@ count=%@",field,counts[field]]);
    for(NSString *state in [states.allKeys sortedArrayUsingSelector:@selector(compare:)])
        MirrorMenuProbeAppend([NSString stringWithFormat:@"  STRUCTURAL STATE %@ count=%@",state,states[state]]);
}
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
    @try {
        id proto=MirrorMenuTestGet(element,@"protoText");
        MirrorMenuSwitchSummarizeProto(proto);
    } @catch(__unused NSException *error) {MirrorMenuProbeAppend(@"ELEMENT proto summary interrupted");}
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
static void MirrorMenuSwitchInspectAction(id action) {
    id button=MirrorMenuTestRead(action,"_button");
    if(![MirrorMenuProbeClass(button) isEqualToString:@"YTMenuItemElementsMDCButton"])return;
    id view=MirrorMenuTestRead(button,"_elementView");
    if([view isKindOfClass:UIView.class]) MirrorMenuSwitchInspectView(view,@"native action factory");
}
static BOOL MirrorMenuSwitchClassInherits(Class cls,Class parent) {
    if(!cls || !parent)return NO;
    for(Class c=cls;c;c=class_getSuperclass(c))if(c==parent)return YES;
    return NO;
}
static void MirrorMenuSwitchInventory(void) {
    if(!MirrorMenuSwitchElementsSeen) MirrorMenuSwitchElementsSeen=[NSMutableSet set];
    [MirrorMenuSwitchElementsSeen removeAllObjects];
    static BOOL done;if(done)return;done=YES;
    @try {
        for(NSString *name in @[@"ELMElement",@"ELMComponent",@"ELMView",@"YTELMView",
            @"ELMAnimatedVectorViewObjC",@"ELMAnimatedVectorViewBase",@"LOTAnimationView",
            @"YTAutonavSwitch",@"YTMenuItemElementsMDCButton",@"YTMenuItemMDCButton",@"GOODialogActionMDCButton"]) {
            Class cls=NSClassFromString(name);
            if(cls) MirrorMenuProbeDescribeClass(cls);
        }
        unsigned count=0;Class *classes=objc_copyClassList(&count);
        NSMutableArray<NSString *> *controls=[NSMutableArray array],*builders=[NSMutableArray array];
        for(unsigned i=0;i<count;i++) {
            Class cls=classes[i];
            NSString *name=NSStringFromClass(cls),*n=name.lowercaseString;
            BOOL host=MirrorMenuProbeHostClass(cls);
            if(!host)continue;
            if(([n containsString:@"switch"] || [n containsString:@"toggle"]) &&
                MirrorMenuSwitchClassInherits(cls,UIView.class)) [controls addObject:name];
            if(([n hasPrefix:@"elm"] || [n hasPrefix:@"ytelm"]) &&
                ([n containsString:@"parser"] || [n containsString:@"builder"] || [n containsString:@"decoder"] ||
                 [n containsString:@"deserialize"] || [n containsString:@"elementfactory"])) [builders addObject:name];
        }
        free(classes);
        [controls sortUsingSelector:@selector(compare:)];[builders sortUsingSelector:@selector(compare:)];
        MirrorMenuProbeAppend([NSString stringWithFormat:@"SWITCH CONTROL CANDIDATES %lu",(unsigned long)controls.count]);
        NSUInteger shown=0;
        for(NSString *name in controls) {
            if(shown++>=28)break;
            Class cls=NSClassFromString(name);
            MirrorMenuProbeAppend([NSString stringWithFormat:@"  CONTROL %@ superclass=%@ UIControl=%d",name,
                NSStringFromClass(class_getSuperclass(cls)),MirrorMenuSwitchClassInherits(cls,UIControl.class)]);
            MirrorMenuProbeDescribeClass(cls);
        }
        MirrorMenuProbeAppend([NSString stringWithFormat:@"ELEMENT BUILDER CANDIDATES %lu",(unsigned long)builders.count]);
        shown=0;
        for(NSString *name in builders) {
            if(shown++>=20)break;
            MirrorMenuProbeAppend([NSString stringWithFormat:@"  BUILDER %@",name]);
            MirrorMenuProbeDescribeClass(NSClassFromString(name));
        }
    } @catch(__unused NSException *error) {MirrorMenuProbeAppend(@"SWITCH inventory interrupted");}
}
