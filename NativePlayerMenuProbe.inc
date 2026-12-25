// Development-only, opt-in menu inspection. No menu injection or playback changes.
static NSMutableString *MirrorMenuProbeLog;
static NSMutableSet<NSString *> *MirrorMenuProbeClasses;
static NSMutableSet<NSString *> *MirrorMenuProbeObjects;
static CFAbsoluteTime MirrorMenuProbeUntil;
static __weak UIWindow *MirrorMenuProbeArmedWindow;
static NSUInteger MirrorMenuProbeActions;
static NSUInteger MirrorMenuProbeSnapshots, MirrorMenuProbeTouches;
static char MirrorMenuProbeWindowKey, MirrorMenuProbeExportKey;
static const NSUInteger MirrorMenuProbeLimit = 650000;

static NSString *MirrorMenuProbeClass(id object) {
    return object ? NSStringFromClass([object class]) : @"nil";
}
static void MirrorMenuProbeAppend(NSString *line) {
    if (!MirrorMenuProbeLog) MirrorMenuProbeLog = [NSMutableString stringWithString:
        [NSString stringWithFormat:@"YTMirror 0.4.67-probe | %@ | iOS %@\n",
            [NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleShortVersionString"],UIDevice.currentDevice.systemVersion]];
    if (MirrorMenuProbeLog.length + line.length + 1 > MirrorMenuProbeLimit) return;
    [MirrorMenuProbeLog appendFormat:@"%@\n",line];
}
static BOOL MirrorMenuProbeRelevant(NSString *name) {
    NSString *lower=name.lowercaseString;
    for (NSString *term in @[@"menu",@"sheet",@"setting",@"action",@"switch",@"toggle",@"renderer",@"command",
                             @"endpoint",@"item",@"entry",@"model",@"section",@"delegate",@"selection",@"present",
                             @"overlay",@"option",@"context",@"handler",@"tap",@"button",@"select",@"checked",
                             @"enabled",@"accessory",@"switch",@"list",@"panel",@"dismiss",@"dataSource"]) {
        if ([lower containsString:term.lowercaseString]) return YES;
    }
    return NO;
}
static BOOL MirrorMenuProbeHostClass(Class cls) {
    NSString *name=NSStringFromClass(cls);
    return [name hasPrefix:@"YT"] || [name hasPrefix:@"GOO"] || [name hasPrefix:@"AS"] ||
        [name hasPrefix:@"ELM"] || [name hasPrefix:@"GMD"];
}
static void MirrorMenuProbeDescribeClass(Class cls) {
    if (!cls || !MirrorMenuProbeHostClass(cls)) return;
    if (!MirrorMenuProbeClasses) MirrorMenuProbeClasses=[NSMutableSet set];
    NSString *name=NSStringFromClass(cls);
    if ([MirrorMenuProbeClasses containsObject:name] || MirrorMenuProbeClasses.count>=180) return;
    [MirrorMenuProbeClasses addObject:name];
    MirrorMenuProbeAppend([NSString stringWithFormat:@"CLASS %@ : %@",name,NSStringFromClass(class_getSuperclass(cls))]);
    for (int kind=0;kind<2;kind++) {
        Class target=kind ? object_getClass(cls) : cls;
        unsigned count=0; Method *methods=class_copyMethodList(target,&count);
        NSUInteger shown=0;
        for (unsigned i=0;i<count && shown<85;i++) {
            NSString *sel=NSStringFromSelector(method_getName(methods[i]));
            if (!MirrorMenuProbeRelevant(sel) && ![sel hasPrefix:@"init"]) continue;
            const char *encoding=method_getTypeEncoding(methods[i]);
            MirrorMenuProbeAppend([NSString stringWithFormat:@"  %c %@ %s",kind?'+':'-',sel,encoding?:"?"]);
            shown++;
        }
        free(methods);
    }
    unsigned count=0; Ivar *ivars=class_copyIvarList(cls,&count);
    NSUInteger shown=0;
    for (unsigned i=0;i<count && shown<55;i++) {
        NSString *ivar=[NSString stringWithUTF8String:ivar_getName(ivars[i])];
        if (!MirrorMenuProbeRelevant(ivar)) continue;
        MirrorMenuProbeAppend([NSString stringWithFormat:@"  ivar %@ %s",ivar,ivar_getTypeEncoding(ivars[i])?:"?"]);
        shown++;
    }
    free(ivars);
}
// Read object-valued, semantically named ivars only; never call private getters or print contents.
static void MirrorMenuProbeDescribeObject(id object,NSUInteger depth) {
    if (!object || depth>1 || !MirrorMenuProbeHostClass([object class])) return;
    if (!MirrorMenuProbeObjects) MirrorMenuProbeObjects=[NSMutableSet set];
    NSString *key=[NSString stringWithFormat:@"%p",(__bridge void *)object];
    if ([MirrorMenuProbeObjects containsObject:key] || MirrorMenuProbeObjects.count>=240) return;
    [MirrorMenuProbeObjects addObject:key];
    for (Class cls=[object class];MirrorMenuProbeHostClass(cls);cls=class_getSuperclass(cls)) {
        MirrorMenuProbeDescribeClass(cls);
        unsigned count=0; Ivar *ivars=class_copyIvarList(cls,&count);
        NSUInteger shown=0;
        for (unsigned i=0;i<count && shown<30;i++) {
            const char *type=ivar_getTypeEncoding(ivars[i]);
            NSString *name=[NSString stringWithUTF8String:ivar_getName(ivars[i])];
            NSString *lower=name.lowercaseString;
            if (!type || type[0]!='@' || type[1]=='?' || !MirrorMenuProbeRelevant(name)) continue;
            // Skip handlers/closures, unrelated text, images, and mutable scalar state.
            if ([lower containsString:@"block"] || [lower containsString:@"handler"] ||
                [lower containsString:@"label"] || [lower containsString:@"image"] ||
                [lower containsString:@"text"] || [lower containsString:@"title"]) continue;
            id value=nil;
            @try { value=object_getIvar(object,ivars[i]); } @catch (__unused NSException *error) {}
            if (!value) continue;
            MirrorMenuProbeAppend([NSString stringWithFormat:@"  OBJECT %@.%@ -> %@",MirrorMenuProbeClass(object),name,MirrorMenuProbeClass(value)]);
            shown++;
            if ([value isKindOfClass:NSArray.class]) {
                NSArray *array=value;
                NSUInteger limit=MIN(array.count,(NSUInteger)10);
                for (NSUInteger n=0;n<limit;n++) {
                    id item=array[n];
                    MirrorMenuProbeAppend([NSString stringWithFormat:@"    item[%lu] %@",(unsigned long)n,MirrorMenuProbeClass(item)]);
                    if (depth==0) MirrorMenuProbeDescribeObject(item,1);
                }
            } else if (depth==0) MirrorMenuProbeDescribeObject(value,1);
        }
        free(ivars);
    }
}
static NSString *MirrorMenuProbeControl(UIView *view) {
    if (![view isKindOfClass:UIControl.class]) return @"";
    UIControl *control=(UIControl *)view;
    NSMutableString *info=[NSMutableString stringWithFormat:@" enabled=%d selected=%d",control.enabled,control.selected];
    if ([control isKindOfClass:UISwitch.class]) [info appendFormat:@" on=%d",((UISwitch *)control).on];
    for (id target in control.allTargets) {
        for (NSNumber *mask in @[@(UIControlEventTouchUpInside),@(UIControlEventValueChanged),@(UIControlEventPrimaryActionTriggered)]) {
            NSArray *actions=[control actionsForTarget:target==NSNull.null ? nil : target forControlEvent:mask.unsignedIntegerValue];
            if (actions.count) [info appendFormat:@" target=%@ event=%@ actions=%@",MirrorMenuProbeClass(target),mask,[actions componentsJoinedByString:@","]];
        }
    }
    return info;
}
static void MirrorMenuProbeController(UIViewController *controller,NSUInteger depth) {
    if (!controller || depth>5) return;
    MirrorMenuProbeAppend([NSString stringWithFormat:@"CONTROLLER depth=%lu %@ visible=%d",
        (unsigned long)depth,MirrorMenuProbeClass(controller),controller.viewIfLoaded.window!=nil]);
    MirrorMenuProbeDescribeObject(controller,0);
    if (controller.presentedViewController) MirrorMenuProbeController(controller.presentedViewController,depth+1);
    for (UIViewController *child in controller.childViewControllers) {
        if (child!=controller.presentedViewController && child.viewIfLoaded.window) MirrorMenuProbeController(child,depth+1);
    }
}
static void MirrorMenuProbeInventory(void) {
    static BOOL done; if(done)return;done=YES;
    unsigned count=0; Class *classes=objc_copyClassList(&count);
    NSMutableArray<NSString *> *names=[NSMutableArray array];
    for(unsigned i=0;i<count;i++) {
        Class cls=classes[i]; if(!MirrorMenuProbeHostClass(cls)) continue;
        NSString *name=NSStringFromClass(cls), *lower=name.lowercaseString;
        if ([lower containsString:@"menu"] || [lower containsString:@"actionsheet"] ||
            [lower containsString:@"switch"] || [lower containsString:@"toggle"] ||
            [lower containsString:@"playbacksetting"] || [lower containsString:@"playeroption"] ||
            [lower containsString:@"reelaction"] || [lower containsString:@"shortsaction"]) [names addObject:name];
    }
    free(classes);
    [names sortUsingSelector:@selector(compare:)];
    MirrorMenuProbeAppend([NSString stringWithFormat:@"CANDIDATE CLASS NAMES total=%lu",(unsigned long)names.count]);
    for(NSUInteger i=0;i<MIN(names.count,(NSUInteger)350);i++) MirrorMenuProbeAppend(names[i]);
}
static void MirrorMenuProbeSnapshot(UIWindow *window) {
    if (!window || MirrorMenuProbeSnapshots>=12) return;
    MirrorMenuProbeSnapshots++;
    // Per-snapshot objects: the same renderer/view can acquire different state.
    [MirrorMenuProbeObjects removeAllObjects];
    MirrorMenuProbeAppend([NSString stringWithFormat:@"\n===== SNAPSHOT %lu | window=%@ =====",(unsigned long)MirrorMenuProbeSnapshots,MirrorMenuProbeClass(window)]);
    MirrorMenuProbeController(window.rootViewController,0);
    NSMutableArray<UIView *> *stack=[NSMutableArray arrayWithObject:window];
    NSUInteger visited=0;
    while(stack.count && visited<450) {
        UIView *view=stack.lastObject;[stack removeLastObject];
        if(view.hidden || view.alpha<0.01 || !view.window) continue;
        visited++;
        UIView *parent=view.superview;
        NSString *name=MirrorMenuProbeClass(view);
        CGRect rect=[view convertRect:view.bounds toView:window];
        if (!CGRectIntersectsRect(rect,window.bounds) && view!=window) continue;
        MirrorMenuProbeAppend([NSString stringWithFormat:@"VIEW %@ parent=%@ frame=%@%@",
            name,MirrorMenuProbeClass(parent),NSStringFromCGRect(rect),MirrorMenuProbeControl(view)]);
        if (MirrorMenuProbeHostClass(view.class) && (MirrorMenuProbeRelevant(name) || [view isKindOfClass:UIControl.class])) {
            MirrorMenuProbeDescribeObject(view,0);
        }
        // Push in display order so top-most, late-added children are inspected first.
        [stack addObjectsFromArray:view.subviews];
    }
    MirrorMenuProbeAppend([NSString stringWithFormat:@"VIEW NODES %lu (limit 450)",(unsigned long)visited]);
    MirrorMenuProbeInventory();
    MirrorMenuProbeTouches=0; MirrorMenuProbeActions=0; MirrorMenuProbeArmedWindow=window; MirrorMenuProbeUntil=CFAbsoluteTimeGetCurrent()+25;
}
static BOOL MirrorMenuProbeArmed(void) {
    return MirrorMenuProbeUntil>CFAbsoluteTimeGetCurrent() && MirrorMenuProbeTouches<5;
}
static void MirrorMenuProbeObserveTouch(UIEvent *event) {
    if (!MirrorMenuProbeArmed() || event.type!=UIEventTypeTouches || event.allTouches.count!=1) return;
    UITouch *touch=event.allTouches.anyObject;
    if (touch.phase!=UITouchPhaseEnded) return;
    MirrorMenuProbeTouches++;
    UIView *view=touch.view;
    MirrorMenuProbeAppend([NSString stringWithFormat:@"TOUCH_END %lu",(unsigned long)MirrorMenuProbeTouches]);
    for (NSUInteger depth=0;view && depth<10;depth++,view=view.superview) {
        MirrorMenuProbeAppend([NSString stringWithFormat:@"  %@%@",MirrorMenuProbeClass(view),MirrorMenuProbeControl(view)]);
        for (UIGestureRecognizer *g in view.gestureRecognizers)
            MirrorMenuProbeAppend([NSString stringWithFormat:@"    gesture %@ state=%ld",MirrorMenuProbeClass(g),(long)g.state]);
        MirrorMenuProbeDescribeObject(view,0);
    }
}
@interface YTMirrorMenuProbeGesture : NSObject <UIGestureRecognizerDelegate>
- (void)capture:(UILongPressGestureRecognizer *)gesture;
- (void)exportLog:(UITapGestureRecognizer *)gesture;
@end
@implementation YTMirrorMenuProbeGesture
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)gesture shouldRecognizeSimultaneouslyWithGestureRecognizer:(UIGestureRecognizer *)other {
    return NO;
}
- (void)capture:(UILongPressGestureRecognizer *)gesture {
    if (gesture.state!=UIGestureRecognizerStateBegan) return;
    UIWindow *window=(UIWindow *)gesture.view;
    @try {
        MirrorMenuProbeSnapshot(window);
        UIImpactFeedbackGenerator *feedback=[[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleLight];
        [feedback impactOccurred];
    } @catch (__unused NSException *error) { MirrorMenuProbeAppend(@"Snapshot interrupted"); }
}
- (void)exportLog:(UITapGestureRecognizer *)gesture {
    if (gesture.state!=UIGestureRecognizerStateRecognized) return;
    MirrorMenuProbeUntil=0; MirrorMenuProbeArmedWindow=nil;
    if (!MirrorMenuProbeLog.length) MirrorMenuProbeAppend(@"No menu snapshots captured.");
    UIWindow *window=gesture.view.window;
    UIViewController *owner=window.rootViewController;
    while(owner.presentedViewController && !owner.presentedViewController.isBeingDismissed) owner=owner.presentedViewController;
    if(!owner || owner.isBeingDismissed) return;
    NSString *name=[NSString stringWithFormat:@"YTMirror-Menu-Probe-%@.txt",NSUUID.UUID.UUIDString];
    NSURL *url=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:name]];
    if(![MirrorMenuProbeLog writeToURL:url atomically:YES encoding:NSUTF8StringEncoding error:nil])return;
    UIActivityViewController *share=[[UIActivityViewController alloc] initWithActivityItems:@[url] applicationActivities:nil];
    share.popoverPresentationController.sourceView=gesture.view;
    share.popoverPresentationController.sourceRect=gesture.view.bounds;
    [owner presentViewController:share animated:YES completion:nil];
}
@end
static YTMirrorMenuProbeGesture *MirrorMenuProbeTarget(void) {
    static YTMirrorMenuProbeGesture *target;
    if(!target)target=[YTMirrorMenuProbeGesture new];
    return target;
}
static void MirrorMenuProbeAttachWindow(UIWindow *window) {
    if (![window isKindOfClass:UIWindow.class] || objc_getAssociatedObject(window,&MirrorMenuProbeWindowKey)) return;
    NSString *name=MirrorMenuProbeClass(window).lowercaseString;
    if([name containsString:@"keyboard"] || [name containsString:@"texteffects"]) return;
    YTMirrorMenuProbeGesture *target=MirrorMenuProbeTarget();
    UILongPressGestureRecognizer *gesture=[[UILongPressGestureRecognizer alloc] initWithTarget:target action:@selector(capture:)];
    gesture.minimumPressDuration=0.65; gesture.numberOfTouchesRequired=2;
    gesture.cancelsTouchesInView=YES;gesture.delaysTouchesBegan=NO;gesture.delaysTouchesEnded=NO;
    gesture.delegate=target;
    [window addGestureRecognizer:gesture];
    objc_setAssociatedObject(window,&MirrorMenuProbeWindowKey,gesture,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
static void MirrorMenuProbeAttachExport(UIView *box) {
    if (!box || objc_getAssociatedObject(box,&MirrorMenuProbeExportKey))return;
    UITapGestureRecognizer *gesture=[[UITapGestureRecognizer alloc] initWithTarget:MirrorMenuProbeTarget() action:@selector(exportLog:)];
    gesture.numberOfTouchesRequired=2;gesture.numberOfTapsRequired=2;
    gesture.cancelsTouchesInView=YES;gesture.delaysTouchesBegan=NO;gesture.delaysTouchesEnded=NO;
    [box addGestureRecognizer:gesture];
    objc_setAssociatedObject(box,&MirrorMenuProbeExportKey,gesture,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
static void MirrorMenuProbeAttachExistingWindows(void) {
    for (UIScene *scene in UIApplication.sharedApplication.connectedScenes)
        if ([scene isKindOfClass:UIWindowScene.class])
            for(UIWindow *window in ((UIWindowScene *)scene).windows) MirrorMenuProbeAttachWindow(window);
}
static void MirrorMenuProbeInstall(void) {
    static BOOL installed; if(installed)return;installed=YES;
    for (NSNotificationName name in @[UIWindowDidBecomeKeyNotification,UIWindowDidBecomeVisibleNotification])
        [NSNotificationCenter.defaultCenter addObserverForName:name object:nil queue:NSOperationQueue.mainQueue
            usingBlock:^(NSNotification *note){MirrorMenuProbeAttachWindow(note.object);}];
    [NSNotificationCenter.defaultCenter addObserverForName:UIApplicationDidBecomeActiveNotification object:nil queue:NSOperationQueue.mainQueue
        usingBlock:^(__unused NSNotification *note){MirrorMenuProbeAttachExistingWindows();}];
    MirrorMenuProbeAttachExistingWindows();

    // Forward all host actions exactly as before. Only the manually armed window is traced.
    SEL sendEvent=@selector(sendEvent:);
    Method eventMethod=class_getInstanceMethod(UIWindow.class,sendEvent);
    if(eventMethod && method_getNumberOfArguments(eventMethod)==3) {
        IMP original=method_getImplementation(eventMethod);
        IMP hook=imp_implementationWithBlock(^(UIWindow *window,UIEvent *event){
            if(NSThread.isMainThread && window==MirrorMenuProbeArmedWindow && MirrorMenuProbeArmed()) {
                @try { MirrorMenuProbeObserveTouch(event); } @catch (__unused NSException *error) {}
            }
            ((void(*)(id,SEL,id))original)(window,sendEvent,event);
        });
        InstallHook(UIWindow.class,sendEvent,eventMethod,hook);
    }
    SEL sendAction=@selector(sendAction:to:from:forEvent:);
    Method actionMethod=class_getInstanceMethod(UIApplication.class,sendAction);
    if(actionMethod && method_getNumberOfArguments(actionMethod)==6) {
        IMP original=method_getImplementation(actionMethod);
        IMP hook=imp_implementationWithBlock(^BOOL(UIApplication *app,SEL action,id target,id sender,UIEvent *event){
            if(NSThread.isMainThread && MirrorMenuProbeArmedWindow && MirrorMenuProbeActions<60 && MirrorMenuProbeTouches<=5 && MirrorMenuProbeUntil>CFAbsoluteTimeGetCurrent() &&
                (![sender isKindOfClass:UIView.class] || ((UIView *)sender).window==MirrorMenuProbeArmedWindow)){
                MirrorMenuProbeActions++;
                @try {MirrorMenuProbeAppend([NSString stringWithFormat:@"ACTION %@ target=%@ sender=%@",
                    NSStringFromSelector(action),MirrorMenuProbeClass(target),MirrorMenuProbeClass(sender)]);}
                @catch (__unused NSException *error) {}
            }
            return ((BOOL(*)(id,SEL,SEL,id,id,id))original)(app,sendAction,action,target,sender,event);
        });
        InstallHook(UIApplication.class,sendAction,actionMethod,hook);
    }
}
