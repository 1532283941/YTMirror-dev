// Development-only. Test row is appended during native menu generation.
// The test row never reads or modifies mirror memory or playback sessions.
static char MirrorMenuTestAttachedKey;
static __weak UIView *MirrorMenuTestGearSender;
static CFAbsoluteTime MirrorMenuTestGearUntil;
static NSUInteger MirrorMenuTestEvents;
static BOOL MirrorMenuTestRegularState, MirrorMenuTestShortsState;

static BOOL MirrorMenuTestMethodMatches(Method method,char result,const char *arguments) {
    if(!method || method_getNumberOfArguments(method)!=strlen(arguments)+2) return NO;
    char *type=method_copyReturnType(method);
    BOOL valid=type && type[0]==result;
    free(type);
    for(unsigned i=0;valid && arguments[i];i++) {
        type=method_copyArgumentType(method,i+2);
        valid=type && type[0]==arguments[i];
        free(type);
    }
    return valid;
}
static id MirrorMenuTestRead(id object,const char *name) {
    if(!object) return nil;
    Ivar ivar=class_getInstanceVariable([object class],name);
    const char *type=ivar?ivar_getTypeEncoding(ivar):NULL;
    if(!type || type[0]!='@') return nil;
    return object_getIvar(object,ivar);
}
static id MirrorMenuTestGet(id object,NSString *name) {
    if(!object) return nil;
    SEL sel=NSSelectorFromString(name);
    Method m=class_getInstanceMethod([object class],sel);
    if(!MirrorMenuTestMethodMatches(m,'@',"")) return nil;
    return ((id(*)(id,SEL))objc_msgSend)(object,sel);
}
// Inspect the existing native block signature using the documented Blocks ABI layout.
// It is never invoked or captured in a test block. Unsupported shapes are rejected.
struct MirrorMenuTestBlockLayout {
    const void *isa;
    int flags;
    int reserved;
    void (*invoke)(void *,...);
    const unsigned char *descriptor;
};
static NSUInteger MirrorMenuTestInspectHandler(id handler) {
    if(!handler || ![MirrorMenuProbeClass(handler) containsString:@"Block"]) return 0;
    const struct MirrorMenuTestBlockLayout *block=(__bridge const void *)handler;
    const unsigned int flags=(unsigned int)block->flags;
    if(!(flags & (1u<<30)) || !block->descriptor) return 0;
    const unsigned char *cursor=block->descriptor+2*sizeof(unsigned long);
    if(flags & (1u<<25)) cursor+=2*sizeof(void *);
    const char *encoding=NULL;
    memcpy(&encoding,cursor,sizeof(encoding));
    if(!encoding) return 0;
    NSMethodSignature *signature=[NSMethodSignature signatureWithObjCTypes:encoding];
    if(!signature) return 0;
    NSUInteger count=signature.numberOfArguments;
    const char *result=signature.methodReturnType;
    if(!result || result[0]!='v' || count<1 || count>2) {
        MirrorMenuProbeAppend([NSString stringWithFormat:@"NATIVE HANDLER unsupported signature=%s",encoding]);
        return 0;
    }
    const char *first=[signature getArgumentTypeAtIndex:0];
    if(!first || first[0]!='@') return 0;
    if(count==2) {
        const char *arg=[signature getArgumentTypeAtIndex:1];
        if(!arg || arg[0]!='@' || arg[1]=='?') {
            MirrorMenuProbeAppend([NSString stringWithFormat:@"NATIVE HANDLER unsupported signature=%s",encoding]);
            return 0;
        }
    }
    MirrorMenuProbeAppend([NSString stringWithFormat:@"NATIVE HANDLER supported signature=%s",encoding]);
    return count; // 1: no explicit arguments; 2: one object argument.
}
static BOOL MirrorMenuTestHasAncestor(UIView *view,NSString *className) {
    Class cls=NSClassFromString(className);
    if(!cls) return NO;
    for(UIView *v=view;v;v=v.superview) if([v isKindOfClass:cls]) return YES;
    return NO;
}
static NSArray<UIViewController *> *MirrorMenuTestControllers(UIWindow *window) {
    if(!window.rootViewController) return @[];
    NSMutableArray<UIViewController *> *stack=[NSMutableArray arrayWithObject:window.rootViewController];
    NSMutableArray<UIViewController *> *result=[NSMutableArray array];
    NSHashTable *seen=[NSHashTable hashTableWithOptions:NSPointerFunctionsObjectPointerPersonality];
    while(stack.count && result.count<120) {
        UIViewController *vc=stack.lastObject;
        [stack removeLastObject];
        if([seen containsObject:vc]) continue;
        [seen addObject:vc];[result addObject:vc];
        [stack addObjectsFromArray:vc.childViewControllers];
        if(vc.presentedViewController) [stack addObject:vc.presentedViewController];
    }
    return result;
}
// Minimal event diagnostics for the experiment itself; detailed inspection remains opt-in.
static void MirrorMenuTestEvent(NSString *line) {
    if(MirrorMenuTestEvents++<80) MirrorMenuProbeAppend(line);
}
static BOOL MirrorMenuTestIsOurAction(id action) {
    if(!action) return NO;
    if(objc_getAssociatedObject(action,&MirrorMenuTestAttachedKey)) return YES;
    if(![MirrorMenuProbeClass(action) isEqualToString:@"YTActionSheetAction"]) return NO;
    id identifier=MirrorMenuTestRead(action,"_accessibilityIdentifier");
    return [identifier isKindOfClass:NSString.class] && [identifier isEqualToString:@"YTMirror.LocalMenuTest"];
}
static BOOL MirrorMenuTestVisibleReel(UIWindow *window) {
    for(UIViewController *vc in MirrorMenuTestControllers(window)) {
        if(vc.viewIfLoaded.window==window &&
           [@[@"YTAppReelWatchRootViewController",@"YTReelWatchRootViewController"] containsObject:MirrorMenuProbeClass(vc)]) return YES;
    }
    return NO;
}
static void MirrorMenuTestToggle(NSUInteger kind) {
    BOOL *state=kind==1?&MirrorMenuTestRegularState:&MirrorMenuTestShortsState;
    *state=!*state;
    MirrorMenuTestEvent([NSString stringWithFormat:@"TEST callback mode=%@ state=%d",kind==1?@"normal":@"shorts",*state]);
}
static id MirrorMenuTestMakeAction(NSUInteger kind) {
    Class actionClass=NSClassFromString(@"YTActionSheetAction");
    SEL factory=NSSelectorFromString(@"actionWithTitle:currentValue:iconImage:accessibilityIdentifier:handler:");
    SEL dismiss=NSSelectorFromString(@"setShouldDismissOnAction:");
    if(!MirrorMenuTestMethodMatches(class_getClassMethod(actionClass,factory),'@',"@@@@@") ||
       !MirrorMenuTestMethodMatches(class_getInstanceMethod(actionClass,dismiss),'v',"B")) {
        MirrorMenuTestEvent(@"TEST skipped: action factory ABI mismatch");
        return nil;
    }
    BOOL state=kind==1?MirrorMenuTestRegularState:MirrorMenuTestShortsState;
    // The native presenter was observed passing a YTActionSheetAction object to handlers.
    // Accept that argument; only our independent dev state changes.
    void (^callback)(id)=[^(__unused id action){MirrorMenuTestToggle(kind);} copy];
    UIImage *icon=[UIImage systemImageNamed:@"checkmark.circle"];
    id action=((id(*)(id,SEL,id,id,id,id,id))objc_msgSend)(actionClass,factory,
        @"YTMirror 测试",state?@"开启":@"关闭",icon,@"YTMirror.LocalMenuTest",callback);
    if(![action isKindOfClass:actionClass]) {
        MirrorMenuTestEvent(@"TEST factory did not return a native action");
        return nil;
    }
    id nativeHandler=MirrorMenuTestRead(action,"_handler");
    if(!nativeHandler || ![MirrorMenuProbeClass(nativeHandler) containsString:@"Block"]) {
        MirrorMenuTestEvent(@"TEST factory did not retain a handler");
        return nil;
    }
    ((void(*)(id,SEL,BOOL))objc_msgSend)(action,dismiss,YES);
    objc_setAssociatedObject(action,&MirrorMenuTestAttachedKey,@(kind),OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    return action;
}
#include "NativeMenuSwitchAttach.inc"
// Only invoked after the host builds its original action array. The gear tap is a
// single-use provenance signal, not a timer or a video-state check.
static id MirrorMenuTestMaybeAppend(id source,id responder,id original) {
    if(!NSThread.isMainThread || ![original isKindOfClass:NSArray.class]) return original;
    NSString *responderName=MirrorMenuProbeClass(responder);
    BOOL normalResponder=[responderName isEqualToString:@"YTMainAppVideoPlayerOverlayViewController"];
    BOOL shortsResponder=[responderName isEqualToString:@"YTELMView"];
    if(!normalResponder && !shortsResponder) return original;
    UIView *gear=nil;
    if(normalResponder) {
        gear=MirrorMenuTestGearSender;
        BOOL pending=gear && CFAbsoluteTimeGetCurrent()<=MirrorMenuTestGearUntil;
        if(!pending) return original;
        // Consume immediately, even if an unexpected action shape causes an early return.
        MirrorMenuTestGearSender=nil;MirrorMenuTestGearUntil=0;
    }
    NSArray *actions=original;
    if(!actions.count || actions.count>32) return original;
    for(id action in actions) if(MirrorMenuTestIsOurAction(action)) return original;
    UIView *sourceView=[source isKindOfClass:UIView.class]?source:nil;
    NSUInteger kind=0,elements=0,ordinary=0,markers=0;
    for(id action in actions) {
        if(![MirrorMenuProbeClass(action) isEqualToString:@"YTActionSheetAction"]) return original;
        id button=MirrorMenuTestRead(action,"_button");
        NSString *name=MirrorMenuProbeClass(button);
        if([name isEqualToString:@"YTMenuItemElementsMDCButton"]) elements++;
        if([name isEqualToString:@"YTMenuItemMDCButton"]) ordinary++;
        if(shortsResponder && [button isKindOfClass:UIView.class]) {
            NSString *label=MirrorMenuProbeKnownLabel(button);
            if([@[@"说明",@"清屏",@"Description",@"Clear display"] containsObject:label]) markers++;
        }
    }
    if(normalResponder) {
        BOOL sourceMatches=sourceView && sourceView==gear &&
            MirrorMenuTestHasAncestor(gear,@"YTMainAppControlsOverlayView");
        MirrorMenuTestEvent([NSString stringWithFormat:@"TEST scope normal source=%@ sourceMatches=%d originalCount=%lu elements=%lu",
            MirrorMenuProbeClass(source),sourceMatches,(unsigned long)actions.count,(unsigned long)elements]);
        if(sourceMatches && elements==actions.count && elements>=3) kind=1;
    } else {
        BOOL sourceMatches=sourceView && sourceView.window &&
            [@[@"_ASDisplayView",@"YTELMView"] containsObject:MirrorMenuProbeClass(sourceView)];
        // Require the two previously verified Shorts-menu rows, plus the visible reel root.
        // Action count is diagnostic only, not an identity constraint.
        if(markers>=2 && ordinary>=2 && sourceMatches && MirrorMenuTestVisibleReel(sourceView.window)) kind=2;
        if(markers || (MirrorMenuProbeUntil>CFAbsoluteTimeGetCurrent() && sourceMatches))
            MirrorMenuTestEvent([NSString stringWithFormat:@"TEST scope shorts source=%@ originalCount=%lu ordinary=%lu markers=%lu matched=%d",
                MirrorMenuProbeClass(source),(unsigned long)actions.count,(unsigned long)ordinary,(unsigned long)markers,kind==2]);
    }
    if(!kind) return original;
    id action=MirrorMenuTestMakeAction(kind);
    if(!action) return original;
    NSMutableArray *updated=[actions mutableCopy];
    // Preserve the original sequence; this test row is appended, not a final position decision.
    [updated addObject:action];
    MirrorMenuTestEvent([NSString stringWithFormat:@"TEST appended mode=%@ before=%lu after=%lu button=%@ state=%d",
        kind==1?@"normal":@"shorts",(unsigned long)actions.count,(unsigned long)updated.count,
        MirrorMenuProbeClass(MirrorMenuTestRead(action,"_button")),kind==1?MirrorMenuTestRegularState:MirrorMenuTestShortsState]);
    id candidate=MirrorAttachProbeMake(kind);
    if(candidate)[updated addObject:candidate];
    return updated;
}
static id MirrorMenuTestSafelyAppend(id source,id responder,id original) {
    @try { return MirrorMenuTestMaybeAppend(source,responder,original); }
    @catch(__unused NSException *error) {
        MirrorMenuTestEvent(@"TEST append interrupted; returning original native actions");
        return original;
    }
}
#include "NativePlayerMenuModels.inc"
#include "NativePlayerElementsUpstream.inc"
#include "NativePlayerElementsDeep.inc"
#include "NativePlayerElementRoute.inc"
#include "NativePlayerSwitchProbe.inc"
static BOOL MirrorMenuTestTraceActive(void) {
    return NSThread.isMainThread && MirrorMenuProbeArmedWindow &&
        MirrorMenuProbeUntil>CFAbsoluteTimeGetCurrent() && MirrorMenuProbeFactoryCalls<65;
}
static void MirrorMenuTestTraceResult(SEL selector,id renderer,id entry,id responder,id result) {
    if(!MirrorMenuTestTraceActive()) return;
    MirrorMenuProbeFactoryCalls++;
    @try {
        MirrorMenuUpstreamFactory(renderer,responder,selector);
        MirrorMenuProbeAppend([NSString stringWithFormat:@"FACTORY %@ renderer=%@ #%p entry=%@ responder=%@ result=%@",
            NSStringFromSelector(selector),MirrorMenuProbeClass(renderer),(__bridge void *)renderer,MirrorMenuProbeClass(entry),
            MirrorMenuProbeClass(responder),MirrorMenuProbeClass(result)]);
        if([renderer isKindOfClass:NSArray.class]) {
            if([result isKindOfClass:NSArray.class]) {
                MirrorMenuProbeAppend([NSString stringWithFormat:@"  FACTORY array renderers=%lu actions=%lu",(unsigned long)[renderer count],(unsigned long)[result count]]);
                NSUInteger index=0;
                for(id item in (NSArray *)result) {
                    if(index>=16) break;
                    id button=MirrorMenuTestRead(item,"_button");
                    MirrorMenuProbeAppend([NSString stringWithFormat:@"    action[%lu] %@ button=%@ #%p",(unsigned long)index++,MirrorMenuProbeClass(item),MirrorMenuProbeClass(button),(__bridge void *)button]);
                }
            }
            NSUInteger n=0;
            for(id item in (NSArray *)renderer) {
                if(n++>=16) break;
                MirrorMenuProbeAppend([NSString stringWithFormat:@"  renderer item %@ ",MirrorMenuProbeClass(item)]);
                MirrorMenuProbeDescribeClass([item class]);
                MirrorMenuElementRouteWrapper(item,n-1);
            }
        } else if(renderer) {
            MirrorMenuProbeDescribeClass([renderer class]);
            MirrorMenuProbeDescribeObject(renderer,0);
            MirrorMenuTestDescribeRenderer(renderer);
        }
        if([MirrorMenuProbeClass(result) isEqualToString:@"YTActionSheetAction"]) {
            id button=MirrorMenuTestRead(result,"_button");
            MirrorMenuProbeAppend([NSString stringWithFormat:@"  FACTORY button=%@ #%p",MirrorMenuProbeClass(button),(__bridge void *)button]);
            MirrorMenuTestInspectHandler(MirrorMenuTestRead(result,"_handler"));
            if([@[@"YTMainAppVideoPlayerOverlayViewController",@"YTELMView"] containsObject:MirrorMenuProbeClass(responder)])
                MirrorMenuSwitchInspectAction(result,[NSString stringWithFormat:@"native action factory renderer=%@",MirrorMenuUpstreamRendererAlias(renderer)]);
        }
    } @catch(__unused NSException *error) {MirrorMenuProbeAppend(@"Factory inspection interrupted");}
}
static void MirrorMenuTestInstallFactoryTrace(void) {
    Class overlay=NSClassFromString(@"YTMainAppControlsOverlayView");
    SEL gearSel=NSSelectorFromString(@"didPressOverflow:");
    Method gearMethod=class_getInstanceMethod(overlay,gearSel);
    if(MirrorMenuTestMethodMatches(gearMethod,'v',"@")) {
        IMP original=method_getImplementation(gearMethod);
        IMP hook=imp_implementationWithBlock(^(id self,id sender){
            if(NSThread.isMainThread && [sender isKindOfClass:UIView.class] &&
               [MirrorMenuProbeClass(sender) isEqualToString:@"YTQTMButton"]) {
                MirrorMenuTestGearSender=sender;MirrorMenuTestGearUntil=CFAbsoluteTimeGetCurrent()+2.0;
            }
            ((void(*)(id,SEL,id))original)(self,gearSel,sender);
        });
        InstallHook(overlay,gearSel,gearMethod,hook);
        MirrorMenuTestEvent(@"TEST gear provenance hook installed");
    } else MirrorMenuTestEvent(@"TEST gear provenance hook unavailable");
    Class menu=NSClassFromString(@"YTMenuController");
    for(NSString *name in @[@"menuItemWithElementRenderer:entry:firstResponder:",
        @"toggleMenuItemWithServiceItemRenderer:entry:firstResponder:",
        @"menuItemWithServiceItemRenderer:entry:firstResponder:"]) {
        SEL sel=NSSelectorFromString(name);
        Method m=class_getInstanceMethod(menu,sel);
        if(!MirrorMenuTestMethodMatches(m,'@',"@@@")) continue;
        IMP original=method_getImplementation(m);
        IMP hook=imp_implementationWithBlock(^id(id self,id renderer,id entry,id responder){
            id result=((id(*)(id,SEL,id,id,id))original)(self,sel,renderer,entry,responder);
            MirrorMenuTestTraceResult(sel,renderer,entry,responder,result);
            return result;
        });
        InstallHook(menu,sel,m,hook);
    }
    SEL arraySel=NSSelectorFromString(@"actionsForRenderers:fromView:entry:firstResponder:");
    Method arrayMethod=class_getInstanceMethod(menu,arraySel);
    if(MirrorMenuTestMethodMatches(arrayMethod,'@',"@@@@")) {
        IMP original=method_getImplementation(arrayMethod);
        IMP hook=imp_implementationWithBlock(^id(id self,id renderers,id view,id entry,id responder){
            id result=((id(*)(id,SEL,id,id,id,id))original)(self,arraySel,renderers,view,entry,responder);
            MirrorMenuTestTraceResult(arraySel,renderers,entry,responder,result);
            return result;
        });
        InstallHook(menu,arraySel,arrayMethod,hook);
    }
    SEL detailedSel=NSSelectorFromString(@"actionsForRenderers:fromView:entry:shouldLogItems:firstResponder:");
    Method detailedMethod=class_getInstanceMethod(menu,detailedSel);
    if(MirrorMenuTestMethodMatches(detailedMethod,'@',"@@@B@")) {
        IMP original=method_getImplementation(detailedMethod);
        IMP hook=imp_implementationWithBlock(^id(id self,id renderers,id view,id entry,BOOL logItems,id responder){
            id result=((id(*)(id,SEL,id,id,id,BOOL,id))original)(self,detailedSel,renderers,view,entry,logItems,responder);
            MirrorMenuTestTraceResult(detailedSel,renderers,entry,responder,result);
            return MirrorMenuTestSafelyAppend(view,responder,result);
        });
        InstallHook(menu,detailedSel,detailedMethod,hook);
        MirrorMenuTestEvent(@"TEST action-array hook installed");
    } else MirrorMenuTestEvent(@"TEST action-array hook unavailable");
    SEL navigationSel=NSSelectorFromString(@"menuItemWithNavigationItemRenderer:fromView:entry:firstResponder:");
    Method navigationMethod=class_getInstanceMethod(menu,navigationSel);
    if(MirrorMenuTestMethodMatches(navigationMethod,'@',"@@@@")) {
        IMP original=method_getImplementation(navigationMethod);
        IMP hook=imp_implementationWithBlock(^id(id self,id renderer,id view,id entry,id responder){
            id result=((id(*)(id,SEL,id,id,id,id))original)(self,navigationSel,renderer,view,entry,responder);
            MirrorMenuTestTraceResult(navigationSel,renderer,entry,responder,result);
            return result;
        });
        InstallHook(menu,navigationSel,navigationMethod,hook);
    }
    SEL logSel=NSSelectorFromString(@"logActionSheetAction:shouldLogItemOverride:withEventType:onFirstResponder:");
    Method logMethod=class_getInstanceMethod(menu,logSel);
    if(MirrorMenuTestMethodMatches(logMethod,'v',"@Bi@")) {
        IMP original=method_getImplementation(logMethod);
        IMP hook=imp_implementationWithBlock(^(id self,id item,BOOL override,int eventType,id responder){
            if(MirrorMenuTestIsOurAction(item)) return;
            ((void(*)(id,SEL,id,BOOL,int,id))original)(self,logSel,item,override,eventType,responder);
        });
        InstallHook(menu,logSel,logMethod,hook);
    }
    Class action=NSClassFromString(@"YTActionSheetAction");
    SEL sel=NSSelectorFromString(@"actionWithElementRenderer:firstResponder:hasInkSplash:sourceEntry:");
    Method m=class_getClassMethod(action,sel);
    if(MirrorMenuTestMethodMatches(m,'@',"@@B@")) {
        IMP original=method_getImplementation(m);
        IMP hook=imp_implementationWithBlock(^id(id cls,id renderer,id responder,BOOL ink,id entry){
            BOOL entered=MirrorMenuUpstreamEnterMaterialization(responder);
            id result=nil;
            @try { result=((id(*)(id,SEL,id,id,BOOL,id))original)(cls,sel,renderer,responder,ink,entry); }
            @finally { MirrorMenuUpstreamLeaveMaterialization(entered); }
            MirrorMenuTestTraceResult(sel,renderer,entry,responder,result);
            return result;
        });
        InstallHook(object_getClass(action),sel,m,hook);
    }
}