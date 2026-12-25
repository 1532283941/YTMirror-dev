#include <string.h>
#include <stddef.h>
// Development-only, automatic local test row with bounded, manually armed inspection.
static NSMutableString *MirrorMenuProbeLog;
static NSMutableSet<NSString *> *MirrorMenuProbeClasses;
static NSMutableSet<NSString *> *MirrorMenuProbeObjects;
static CFAbsoluteTime MirrorMenuProbeUntil;
static __weak UIWindow *MirrorMenuProbeArmedWindow;
static NSUInteger MirrorMenuProbeActions, MirrorMenuProbeFactoryCalls;
static NSUInteger MirrorMenuProbeSnapshots, MirrorMenuProbeTouches;
static char MirrorMenuProbeWindowKey, MirrorMenuProbeExportKey;
static const NSUInteger MirrorMenuProbeLimit = 1200000;

static NSString *MirrorMenuProbeClass(id object) {
    return object ? NSStringFromClass([object class]) : @"nil";
}
static void MirrorMenuProbeAppend(NSString *line) {
    if (!MirrorMenuProbeLog) MirrorMenuProbeLog = [NSMutableString stringWithString:
        [NSString stringWithFormat:@"YTMirror 0.4.73-probe | %@ | iOS %@\n",
            [NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleShortVersionString"],UIDevice.currentDevice.systemVersion]];
    if (MirrorMenuProbeLog.length + line.length + 128 > MirrorMenuProbeLimit) {
        static BOOL truncated;
        if(!truncated) {truncated=YES;[MirrorMenuProbeLog appendString:@"\nLOG LIMIT REACHED; restart YouTube to capture a new session.\n"];}
        return;
    }
    [MirrorMenuProbeLog appendFormat:@"%@\n",line];
}
static BOOL MirrorMenuProbeFocusedClass(Class cls) {
    if (!cls) return NO;
    NSString *n=NSStringFromClass(cls).lowercaseString;
    for (NSString *part in @[@"actionsheet",@"dialogview",@"menuitem",@"menucontroller",@"defaultsheet",
        @"bottomsheet",@"toggle",@"switch",@"showactionsheet",@"listoption",@"elmpbbutton",
        @"elmpbtoggle",@"elmpbaction",@"elmview",@"elmelement",@"elmcomponent",@"animatedvector",@"lotanimation"]) {
        if ([n containsString:part]) return YES;
    }
    return NO;
}
static BOOL MirrorMenuProbeRelevant(NSString *name) {
    NSString *lower=name.lowercaseString;
    for (NSString *term in @[@"menu",@"sheet",@"setting",@"action",@"switch",@"toggle",@"renderer",@"command",
                             @"endpoint",@"item",@"entry",@"model",@"section",@"delegate",@"selection",@"present",
                             @"overlay",@"option",@"context",@"handler",@"tap",@"button",@"select",@"checked",
                             @"enabled",@"accessory",@"switch",@"list",@"panel",@"dismiss",@"dataSource",@"state",@"element",@"proto",@"object",@"view",@"icon",@"init",@"value",@"style"]) {
        if ([lower containsString:term.lowercaseString]) return YES;
    }
    return NO;
}
static BOOL MirrorMenuProbeHostClass(Class cls) {
    NSString *name=NSStringFromClass(cls);
    return [name hasPrefix:@"YT"] || [name hasPrefix:@"GOO"] || [name hasPrefix:@"AS"] || [name hasPrefix:@"_AS"] ||
        [name hasPrefix:@"ELM"] || [name hasPrefix:@"GMD"] || [name hasPrefix:@"MDC"] || [name hasPrefix:@"LOT"] || [name isEqualToString:@"ABCSwitch"];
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
        for (unsigned i=0;i<count && shown<(MirrorMenuProbeFocusedClass(cls)?180:65);i++) {
            NSString *sel=NSStringFromSelector(method_getName(methods[i]));
            if (!MirrorMenuProbeFocusedClass(cls) && !MirrorMenuProbeRelevant(sel) && ![sel hasPrefix:@"init"]) continue;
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
        if (!MirrorMenuProbeFocusedClass(cls) && !MirrorMenuProbeRelevant(ivar)) continue;
        MirrorMenuProbeAppend([NSString stringWithFormat:@"  ivar %@ %s",ivar,ivar_getTypeEncoding(ivars[i])?:"?"]);
        shown++;
    }
    free(ivars);
}
// Only inspect semantically relevant ivars. Do not invoke private methods or log arbitrary text.
static BOOL MirrorMenuProbeStateField(NSString *name) {
    NSString *n=name.lowercaseString;
    if ([n hasPrefix:@"_"]) n=[n substringFromIndex:1];
    return [@[@"on",@"ison",@"checked",@"ischecked",@"selected",@"isselected",@"enabled",@"isenabled",
        @"toggled",@"istoggled",@"active",@"isactive",@"switchon",@"toggleon",@"switchstate",@"togglestate",
        @"checkedstate",@"selectionstate",@"ischeckedstate",@"isdisabled",@"disabled"] containsObject:n];
}
static BOOL MirrorMenuProbeModelField(NSString *name) {
    NSString *n=name.lowercaseString;
    for (NSString *term in @[@"action",@"item",@"renderer",@"command",@"endpoint",@"model",@"element",
        @"context",@"delegate",@"sheet",@"dialog",@"switch",@"toggle",@"object",@"option",@"entry",
        @"button",@"proto",@"list",@"accessory",@"state",@"content",@"view"]) {
        if ([n containsString:term]) return YES;
    }
    return NO;
}
static void MirrorMenuProbeDescribeObject(id object,NSUInteger depth) {
    if (!object || depth>4 || !MirrorMenuProbeHostClass([object class])) return;
    if (!MirrorMenuProbeObjects) MirrorMenuProbeObjects=[NSMutableSet set];
    NSString *key=[NSString stringWithFormat:@"%p",(__bridge void *)object];
    if ([MirrorMenuProbeObjects containsObject:key] || MirrorMenuProbeObjects.count>=140) return;
    [MirrorMenuProbeObjects addObject:key];
    MirrorMenuProbeAppend([NSString stringWithFormat:@"OBJECT %@ #%@ depth=%lu",MirrorMenuProbeClass(object),key,(unsigned long)depth]);
    for (Class cls=[object class];cls && MirrorMenuProbeHostClass(cls);cls=class_getSuperclass(cls)) {
        MirrorMenuProbeDescribeClass(cls);
        unsigned count=0; Ivar *ivars=class_copyIvarList(cls,&count);
        NSUInteger shown=0;
        for (unsigned i=0;i<count && shown<40;i++) {
            Ivar ivar=ivars[i];
            const char *type=ivar_getTypeEncoding(ivar);
            NSString *name=[NSString stringWithUTF8String:ivar_getName(ivar)];
            NSString *lower=name.lowercaseString;
            if (!type) continue;
            // A declared single-byte boolean is read without calling any getter.
            if (MirrorMenuProbeStateField(name) && (strcmp(type,"B")==0 || strcmp(type,"c")==0)) {
                ptrdiff_t offset=ivar_getOffset(ivar);
                if(offset>=0 && (size_t)offset<class_getInstanceSize([object class])) {
                    unsigned char value=0;
                    memcpy(&value,((const unsigned char *)(__bridge const void *)object)+offset,1);
                    MirrorMenuProbeAppend([NSString stringWithFormat:@"  STATE %@.%@=%u",MirrorMenuProbeClass(object),name,(unsigned)value]);
                    shown++;
                }
                continue;
            }
            if (!MirrorMenuProbeModelField(name) || type[0]!='@') continue;
            if (type[1]=='?' || [lower containsString:@"block"] || [lower containsString:@"handler"]) {
                MirrorMenuProbeAppend([NSString stringWithFormat:@"  CALLBACK FIELD %@.%@ %s",MirrorMenuProbeClass(object),name,type]);
                shown++;
                continue;
            }
            if ([lower containsString:@"label"] || [lower containsString:@"image"] ||
                [lower containsString:@"text"] || [lower containsString:@"title"]) continue;
            id value=nil;
            @try { value=object_getIvar(object,ivar); } @catch (__unused NSException *error) {}
            if (!value) continue;
            MirrorMenuProbeAppend([NSString stringWithFormat:@"  LINK %@.%@ -> %@ #%p",MirrorMenuProbeClass(object),name,MirrorMenuProbeClass(value),(__bridge void *)value]);
            shown++;
            if ([value isKindOfClass:NSArray.class]) {
                NSArray *array=value;
                NSUInteger limit=MIN(array.count,(NSUInteger)16);
                MirrorMenuProbeAppend([NSString stringWithFormat:@"    array count=%lu",(unsigned long)array.count]);
                for (NSUInteger n=0;n<limit;n++) {
                    id item=array[n];
                    MirrorMenuProbeAppend([NSString stringWithFormat:@"    item[%lu] %@ #%p",(unsigned long)n,MirrorMenuProbeClass(item),(__bridge void *)item]);
                    if(depth<4 && MirrorMenuProbeHostClass([item class])) MirrorMenuProbeDescribeObject(item,depth+1);
                }
            } else if (depth<4 && MirrorMenuProbeHostClass([value class])) {
                // Limit recursion into application-wide context, delegate and controller graphs.
                if (![lower containsString:@"context"] && (MirrorMenuProbeFocusedClass([value class]) ||
                    (![value isKindOfClass:UIView.class] && ![value isKindOfClass:UIViewController.class] &&
                     ![lower containsString:@"delegate"] && ([lower containsString:@"renderer"] || [lower containsString:@"element"] || [lower containsString:@"command"] || [lower containsString:@"model"] || [lower containsString:@"proto"] || [lower containsString:@"action"])))) {
                    MirrorMenuProbeDescribeObject(value,depth+1);
                }
            }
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
    if (MirrorMenuProbeFocusedClass(controller.class)) MirrorMenuProbeDescribeObject(controller,0);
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
// Known host labels only: correlate rows without recording video titles or arbitrary user text.
static NSString *MirrorMenuProbeKnownLabel(UIView *view) {
    static NSSet<NSString *> *allowed;
    if(!allowed) allowed=[NSSet setWithArray:@[@"画质",@"播放速度",@"字幕",@"锁定屏幕",@"更多",
        @"循环播放视频",@"氛围模式",@"稳定音量",@"休眠定时器",@"帮助和反馈",@"说明",@"清屏",
        @"不感兴趣",@"不推荐此频道",@"举报",@"发送反馈",@"YTMirror 测试",@"Quality",@"Playback speed",
        @"Captions",@"Lock screen",@"More",@"Loop video",@"Ambient mode",@"Stable volume",
        @"Sleep timer",@"Help & feedback",@"Description",@"Clear display",@"Not interested",
        @"Don't recommend channel",@"Report",@"Send feedback"]];
    NSString *label=nil;
    if([view isKindOfClass:UILabel.class]) label=((UILabel *)view).text;
    else if([view isKindOfClass:UIButton.class]) label=((UIButton *)view).currentTitle;
    if(!label.length && [view isKindOfClass:UIControl.class]) label=view.accessibilityLabel;
    return label && [allowed containsObject:label] ? label : @"";
}
static BOOL MirrorMenuProbeVisible(UIView *view,__unused UIWindow *window) {
    if (!view || view.hidden || view.alpha<0.01) return NO;
    // A UIWindow is not required to report itself via -window. Traversal starts
    // at subviews of the explicit window, so ancestry is already established.
    return YES;
}
static UIView *MirrorMenuProbeFindDialog(UIWindow *window) {
    NSMutableArray<UIView *> *stack=[NSMutableArray arrayWithArray:window.subviews];
    NSUInteger scanned=0;
    while(stack.count && scanned++<2000) {
        UIView *v=stack.lastObject;[stack removeLastObject];
        if(!MirrorMenuProbeVisible(v,window)) continue;
        NSString *n=MirrorMenuProbeClass(v);
        if([n containsString:@"DialogView"] && ![n containsString:@"Controller"] &&
            !CGRectIsEmpty(v.bounds)) return v;
        [stack addObjectsFromArray:v.subviews];
    }
    return nil;
}
static NSUInteger MirrorMenuProbeViewTree(UIWindow *window,UIView *dialog) {
    NSMutableArray<UIView *> *stack=dialog?[NSMutableArray arrayWithObject:dialog]:
        [NSMutableArray arrayWithArray:window.subviews];
    NSUInteger visited=0,examined=0,limit=dialog?350:140;
    while(stack.count && visited<limit && examined++<2000) {
        UIView *view=stack.lastObject;[stack removeLastObject];
        if(!MirrorMenuProbeVisible(view,window)) continue;
        CGRect rect=[view convertRect:view.bounds toView:window];
        // Do not prune descendants merely because a structural parent has a zero-sized frame.
        [stack addObjectsFromArray:view.subviews];
        if (!CGRectIntersectsRect(rect,window.bounds) && view!=dialog) continue;
        visited++;
        NSString *label=MirrorMenuProbeKnownLabel(view);
        MirrorMenuProbeAppend([NSString stringWithFormat:@"VIEW %@ #%p parent=%@ #%p frame=%@%@%@",
            MirrorMenuProbeClass(view),(__bridge void *)view,MirrorMenuProbeClass(view.superview),
            (__bridge void *)view.superview,NSStringFromCGRect(rect),MirrorMenuProbeControl(view),
            label.length?[NSString stringWithFormat:@" knownLabel=%@",label]:@""]);
        if (MirrorMenuProbeFocusedClass(view.class) && MirrorMenuProbeHostClass(view.class)) {
            @try { MirrorMenuProbeDescribeObject(view,0); } @catch (__unused NSException *error) { MirrorMenuProbeAppend(@"VIEW model inspection interrupted"); }
        }
    }
    MirrorMenuProbeAppend([NSString stringWithFormat:@"VIEW NODES %lu examined=%lu (limit %lu)",(unsigned long)visited,(unsigned long)examined,(unsigned long)limit]);
    return visited;
}
static void MirrorMenuTestDescribeTargetSchemas(void);
static void MirrorMenuSwitchInventory(void);
static void MirrorMenuElementRouteInventory(void);
static void MirrorMenuSwitchSnapshot(UIView *dialog);
static void MirrorMenuProbeSnapshot(UIWindow *window) {
    if (!window || MirrorMenuProbeSnapshots>=12) return;
    MirrorMenuProbeSnapshots++;
    [MirrorMenuProbeObjects removeAllObjects];
    MirrorMenuProbeAppend([NSString stringWithFormat:@"\n===== SNAPSHOT %lu | window=%@ =====",(unsigned long)MirrorMenuProbeSnapshots,MirrorMenuProbeClass(window)]);
    // Prioritize the exact previously observed classes before the general inventory budget.
    for(NSString *name in @[@"YTActionSheetAction",@"YTDefaultSheetController",@"YTBottomSheetController",
        @"YTElementsDefaultSheetController",@"YTMenuController",@"YTActionSheetDialogViewController",
        @"YTMinimumWidthDialogView",@"GOODialogView",@"GOODialogViewAction",@"YTMenuItemElementsMDCButton",
        @"YTMenuItemMDCButton",@"ELMView",@"ELMPBShowActionSheetCommand",@"ELMAnimatedVectorViewObjC",
        @"ELMPBAnimatedSwitchState",@"ELMPBToggleButtonModel",@"YTIElementRenderer",@"YTIMenuServiceItemRenderer"]) {
        Class cls=NSClassFromString(name);
        if(cls) MirrorMenuProbeDescribeClass(cls);
        else if(MirrorMenuProbeSnapshots==1) MirrorMenuProbeAppend([NSString stringWithFormat:@"CLASS absent %@",name]);
    }
    MirrorMenuTestDescribeTargetSchemas();
    MirrorMenuElementRouteInventory();
    MirrorMenuSwitchInventory();
    UIWindow *captureWindow=window;
    UIView *dialog=MirrorMenuProbeFindDialog(window);
    if(!dialog) {
        for(UIWindow *other in window.windowScene.windows.reverseObjectEnumerator) {
            if(other==window || other.hidden || other.alpha<0.01) continue;
            UIView *candidate=MirrorMenuProbeFindDialog(other);
            if(candidate) {captureWindow=other;dialog=candidate;break;}
        }
    }
    MirrorMenuProbeAppend([NSString stringWithFormat:@"DIALOG %@ #%p window=%@ subviews=%lu",
        MirrorMenuProbeClass(dialog),(__bridge void *)dialog,MirrorMenuProbeClass(captureWindow),
        (unsigned long)captureWindow.subviews.count]);
    if(!dialog) {
        MirrorMenuProbeAppend(@"No dialog yet: factory trace armed for the next menu");
        MirrorMenuProbeTouches=0;MirrorMenuProbeActions=0;MirrorMenuProbeFactoryCalls=0;MirrorMenuProbeArmedWindow=window;MirrorMenuProbeUntil=CFAbsoluteTimeGetCurrent()+25;
        return;
    }
    @try { MirrorMenuSwitchSnapshot(dialog); }
    @catch (__unused NSException *error) { MirrorMenuProbeAppend(@"Switch-target snapshot interrupted"); }
    @try { MirrorMenuProbeController(captureWindow.rootViewController,0); }
    @catch (__unused NSException *error) { MirrorMenuProbeAppend(@"Controller inspection interrupted"); }
    // Always attempt the visible tree even if a specific private model was unavailable.
    @try { MirrorMenuProbeViewTree(captureWindow,dialog); }
    @catch (__unused NSException *error) { MirrorMenuProbeAppend(@"View tree inspection interrupted"); }
    MirrorMenuProbeInventory();
    MirrorMenuProbeTouches=0; MirrorMenuProbeActions=0; MirrorMenuProbeFactoryCalls=0; MirrorMenuProbeArmedWindow=captureWindow; MirrorMenuProbeUntil=CFAbsoluteTimeGetCurrent()+25;
}
static BOOL MirrorMenuProbeArmed(void) {
    return MirrorMenuProbeUntil>CFAbsoluteTimeGetCurrent() && MirrorMenuProbeTouches<5;
}
static void MirrorMenuProbeObserveTouch(UIEvent *event) {
    if (!MirrorMenuProbeArmed() || event.type!=UIEventTypeTouches || event.allTouches.count!=1) return;
    UITouch *touch=event.allTouches.anyObject;
    if (touch.phase!=UITouchPhaseEnded) return;
    MirrorMenuProbeTouches++;
    [MirrorMenuProbeObjects removeAllObjects];
    UIView *view=touch.view;
    MirrorMenuProbeAppend([NSString stringWithFormat:@"TOUCH_END %lu point=%@",(unsigned long)MirrorMenuProbeTouches,NSStringFromCGPoint([touch locationInView:touch.window])]);
    for (NSUInteger depth=0;view && depth<10;depth++,view=view.superview) {
        MirrorMenuProbeAppend([NSString stringWithFormat:@"  %@ #%p%@ knownLabel=%@",MirrorMenuProbeClass(view),(__bridge void *)view,MirrorMenuProbeControl(view),MirrorMenuProbeKnownLabel(view)]);
        for (UIGestureRecognizer *g in view.gestureRecognizers)
            MirrorMenuProbeAppend([NSString stringWithFormat:@"    gesture %@ state=%ld",MirrorMenuProbeClass(g),(long)g.state]);
        if (MirrorMenuProbeFocusedClass(view.class)) MirrorMenuProbeDescribeObject(view,0);
    }
}
#include "NativePlayerMenuTest.inc"
#include "NativeSwitchControlLab.inc"
@interface YTMirrorMenuProbeGesture : NSObject <UIGestureRecognizerDelegate>
- (void)capture:(UILongPressGestureRecognizer *)gesture;
- (void)exportLog:(UITapGestureRecognizer *)gesture;
- (void)openLab:(UITapGestureRecognizer *)gesture;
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
- (void)openLab:(UITapGestureRecognizer *)gesture {
    if(gesture.state==UIGestureRecognizerStateRecognized)MirrorMenuShowSwitchLab(gesture.view);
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
    UITapGestureRecognizer *lab=[[UITapGestureRecognizer alloc] initWithTarget:MirrorMenuProbeTarget() action:@selector(openLab:)];
    lab.numberOfTouchesRequired=2;lab.numberOfTapsRequired=3;lab.cancelsTouchesInView=YES;
    [box addGestureRecognizer:lab];[gesture requireGestureRecognizerToFail:lab];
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
    MirrorMenuTestInstallFactoryTrace();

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
