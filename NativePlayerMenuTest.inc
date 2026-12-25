// Development-only. All mutation is explicitly requested with a three-finger hold.
// The test row never reads or modifies mirror memory or playback sessions.
static char MirrorMenuTestAttachedKey;
static BOOL MirrorMenuTestRegularState, MirrorMenuTestShortsState;
static NSUInteger MirrorMenuTestHandlerKind;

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
static NSUInteger MirrorMenuTestFindHandlerKind(NSArray *actions) {
    NSUInteger kind=0;
    for(id action in actions) {
        if(![MirrorMenuProbeClass(action) isEqualToString:@"YTActionSheetAction"]) continue;
        id handler=MirrorMenuTestRead(action,"_handler");
        NSUInteger found=MirrorMenuTestInspectHandler(handler);
        if(handler && !found) {MirrorMenuProbeAppend(@"TEST skipped: native handler ABI not supported");return 0;}
        if(found && kind && kind!=found) {
            MirrorMenuProbeAppend(@"TEST skipped: native action handler signatures conflict");
            return 0;
        }
        if(found) kind=found;
    }
    if(kind) MirrorMenuTestHandlerKind=kind;
    return kind?:MirrorMenuTestHandlerKind;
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
static id MirrorMenuTestSheetForDialog(NSArray<UIViewController *> *controllers,UIView *dialog) {
    for(UIViewController *vc in controllers) {
        id sheet=nil;
        NSString *name=MirrorMenuProbeClass(vc);
        if([name isEqualToString:@"YTBottomSheetController"]) sheet=MirrorMenuTestRead(vc,"_presentingSheetController");
        else if([name isEqualToString:@"YTActionSheetDialogViewController"] && MirrorMenuTestRead(vc,"_actionSheetView")==dialog)
            sheet=MirrorMenuTestRead(vc,"_delegate");
        if(![MirrorMenuProbeClass(sheet) isEqualToString:@"YTDefaultSheetController"]) continue;
        id actionsController=MirrorMenuTestRead(sheet,"_actionsController");
        if(MirrorMenuTestRead(actionsController,"_actionSheetView")==dialog) return sheet;
    }
    return nil;
}
// Only the exact two previously observed player menu shapes. No injection into other menus.
// The More submenu has seven actions in the tested version and is deliberately excluded.
static NSUInteger MirrorMenuTestClassify(id sheet,NSArray *actions,NSArray<UIViewController *> *controllers) {
    id source=MirrorMenuTestRead(sheet,"_sourceView");
    if(![source isKindOfClass:UIView.class]) return 0;
    NSUInteger elements=0,ordinary=0,shortsMarkers=0;
    for(id action in actions) {
        if(![MirrorMenuProbeClass(action) isEqualToString:@"YTActionSheetAction"]) return 0;
        id button=MirrorMenuTestRead(action,"_button");
        NSString *name=MirrorMenuProbeClass(button);
        if([name isEqualToString:@"YTMenuItemElementsMDCButton"]) elements++;
        if([name isEqualToString:@"YTMenuItemMDCButton"]) ordinary++;
        if([button isKindOfClass:UIView.class]) {
            NSString *label=MirrorMenuProbeKnownLabel(button);
            if([@[@"说明",@"清屏",@"Description",@"Clear display"] containsObject:label]) shortsMarkers++;
        }
    }
    MirrorMenuProbeAppend([NSString stringWithFormat:@"TEST scope source=%@ count=%lu elements=%lu ordinary=%lu shortsMarkers=%lu",
        MirrorMenuProbeClass(source),(unsigned long)actions.count,(unsigned long)elements,(unsigned long)ordinary,(unsigned long)shortsMarkers]);
    if(actions.count==6 && elements==6 && [MirrorMenuProbeClass(source) isEqualToString:@"YTQTMButton"] &&
        MirrorMenuTestHasAncestor(source,@"YTMainAppControlsOverlayView")) return 1;
    BOOL reel=NO;
    for(UIViewController *vc in controllers) {
        if(vc.viewIfLoaded.window && [@[@"YTAppReelWatchRootViewController",@"YTReelWatchRootViewController"] containsObject:MirrorMenuProbeClass(vc)]) {reel=YES;break;}
    }
    if(reel && actions.count==9 && ordinary>=6 && shortsMarkers>=2 &&
        [MirrorMenuProbeClass(source) isEqualToString:@"_ASDisplayView"]) return 2;
    return 0;
}
static void MirrorMenuTestToggle(NSUInteger kind) {
    BOOL *state=kind==1?&MirrorMenuTestRegularState:&MirrorMenuTestShortsState;
    *state=!*state;
    MirrorMenuProbeAppend([NSString stringWithFormat:@"TEST callback mode=%@ state=%d",kind==1?@"normal":@"shorts",*state]);
}
static BOOL MirrorMenuTestInsert(UIWindow *window) {
    if(!NSThread.isMainThread || !window) return NO;
    MirrorMenuProbeAppend(@"===== MANUAL TEST INSERT =====");
    UIView *dialog=MirrorMenuProbeFindDialog(window);
    if(!dialog || ![MirrorMenuProbeClass(dialog) isEqualToString:@"YTMinimumWidthDialogView"]) {
        MirrorMenuProbeAppend(@"TEST skipped: expected visible dialog unavailable");
        return NO;
    }
    NSArray *controllers=MirrorMenuTestControllers(window);
    id sheet=MirrorMenuTestSheetForDialog(controllers,dialog);
    if(!sheet) {MirrorMenuProbeAppend(@"TEST skipped: exact default sheet unavailable");return NO;}
    if(objc_getAssociatedObject(sheet,&MirrorMenuTestAttachedKey)) {
        MirrorMenuProbeAppend(@"TEST already inserted in this sheet");
        return NO;
    }
    SEL presentedSel=NSSelectorFromString(@"isSheetPresented");
    if(!MirrorMenuTestMethodMatches(class_getInstanceMethod([sheet class],presentedSel),'B',"") ||
       !((BOOL(*)(id,SEL))objc_msgSend)(sheet,presentedSel)) {
        MirrorMenuProbeAppend(@"TEST skipped: sheet not fully presented");
        return NO;
    }
    id list=MirrorMenuTestGet(sheet,@"actions");
    if(![list isKindOfClass:NSArray.class]) {MirrorMenuProbeAppend(@"TEST skipped: actions getter unavailable");return NO;}
    NSArray *actions=[list copy];
    NSUInteger kind=MirrorMenuTestClassify(sheet,actions,controllers);
    if(!kind) {MirrorMenuProbeAppend(@"TEST skipped: menu fingerprint not recognized");return NO;}
    NSUInteger handlerKind=MirrorMenuTestFindHandlerKind(actions);
    if(!handlerKind) {MirrorMenuProbeAppend(@"TEST skipped: no supported native handler signature observed yet");return NO;}
    Class actionClass=NSClassFromString(@"YTActionSheetAction");
    SEL factory=NSSelectorFromString(@"actionWithTitle:currentValue:iconImage:accessibilityIdentifier:handler:");
    SEL add=NSSelectorFromString(@"addAction:");
    SEL relayout=NSSelectorFromString(@"relayoutActionSheet");
    SEL dismiss=NSSelectorFromString(@"setShouldDismissOnAction:");
    if(!MirrorMenuTestMethodMatches(class_getClassMethod(actionClass,factory),'@',"@@@@@") ||
       !MirrorMenuTestMethodMatches(class_getInstanceMethod([sheet class],add),'v',"@") ||
       !MirrorMenuTestMethodMatches(class_getInstanceMethod([sheet class],relayout),'v',"") ||
       !MirrorMenuTestMethodMatches(class_getInstanceMethod(actionClass,dismiss),'v',"B")) {
        MirrorMenuProbeAppend(@"TEST skipped: factory/sheet ABI mismatch");
        return NO;
    }
    BOOL state=kind==1?MirrorMenuTestRegularState:MirrorMenuTestShortsState;
    id callback=nil;
    if(handlerKind==1) callback=[^{MirrorMenuTestToggle(kind);} copy];
    else if(handlerKind==2) callback=[^(__unused id argument){MirrorMenuTestToggle(kind);} copy];
    if(!callback) return NO;
    // This intentionally uses a stock SF Symbol solely for the experimental row.
    UIImage *icon=[UIImage systemImageNamed:@"checkmark.circle"];
    id action=((id(*)(id,SEL,id,id,id,id,id))objc_msgSend)(actionClass,factory,
        @"YTMirror 测试",state?@"开启":@"关闭",icon,@"YTMirror.LocalMenuTest",callback);
    if(![action isKindOfClass:actionClass]) {MirrorMenuProbeAppend(@"TEST factory returned no valid action");return NO;}
    ((void(*)(id,SEL,BOOL))objc_msgSend)(action,dismiss,YES);
    // Append, rather than reordering existing native rows. Do not insert a second item in the same sheet.
    objc_setAssociatedObject(sheet,&MirrorMenuTestAttachedKey,@YES,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    ((void(*)(id,SEL,id))objc_msgSend)(sheet,add,action);
    ((void(*)(id,SEL))objc_msgSend)(sheet,relayout);
    id updated=MirrorMenuTestGet(sheet,@"actions");
    id button=MirrorMenuTestRead(action,"_button");
    BOOL contains=[updated isKindOfClass:NSArray.class] && [updated containsObject:action];
    BOOL attached=[button isKindOfClass:UIView.class] && [(UIView *)button isDescendantOfView:dialog];
    MirrorMenuProbeAppend([NSString stringWithFormat:@"TEST result mode=%@ before=%lu after=%lu contains=%d button=%@ attached=%d state=%d",
        kind==1?@"normal":@"shorts",(unsigned long)actions.count,(unsigned long)([updated isKindOfClass:NSArray.class]?[updated count]:0),
        contains,MirrorMenuProbeClass(button),attached,state]);
    return contains;
}
static BOOL MirrorMenuTestTraceActive(void) {
    return NSThread.isMainThread && MirrorMenuProbeArmedWindow &&
        MirrorMenuProbeUntil>CFAbsoluteTimeGetCurrent() && MirrorMenuProbeFactoryCalls<65;
}
static void MirrorMenuTestTraceResult(SEL selector,id renderer,id entry,id responder,id result) {
    if(!MirrorMenuTestTraceActive()) return;
    MirrorMenuProbeFactoryCalls++;
    @try {
        MirrorMenuProbeAppend([NSString stringWithFormat:@"FACTORY %@ renderer=%@ entry=%@ responder=%@ result=%@",
            NSStringFromSelector(selector),MirrorMenuProbeClass(renderer),MirrorMenuProbeClass(entry),
            MirrorMenuProbeClass(responder),MirrorMenuProbeClass(result)]);
        if([renderer isKindOfClass:NSArray.class]) {
            NSUInteger n=0;
            for(id item in (NSArray *)renderer) {
                if(n++>=16) break;
                MirrorMenuProbeAppend([NSString stringWithFormat:@"  renderer item %@ ",MirrorMenuProbeClass(item)]);
                MirrorMenuProbeDescribeClass([item class]);
            }
        } else if(renderer) {
            MirrorMenuProbeDescribeClass([renderer class]);
            MirrorMenuProbeDescribeObject(renderer,0);
        }
        if([MirrorMenuProbeClass(result) isEqualToString:@"YTActionSheetAction"]) {
            id button=MirrorMenuTestRead(result,"_button");
            MirrorMenuProbeAppend([NSString stringWithFormat:@"  FACTORY button=%@",MirrorMenuProbeClass(button)]);
            NSUInteger kind=MirrorMenuTestInspectHandler(MirrorMenuTestRead(result,"_handler"));
            if(kind) MirrorMenuTestHandlerKind=kind;
        }
    } @catch(__unused NSException *error) {MirrorMenuProbeAppend(@"Factory inspection interrupted");}
}
static void MirrorMenuTestInstallFactoryTrace(void) {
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
            return result;
        });
        InstallHook(menu,detailedSel,detailedMethod,hook);
    }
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
    Class action=NSClassFromString(@"YTActionSheetAction");
    SEL sel=NSSelectorFromString(@"actionWithElementRenderer:firstResponder:hasInkSplash:sourceEntry:");
    Method m=class_getClassMethod(action,sel);
    if(MirrorMenuTestMethodMatches(m,'@',"@@B@")) {
        IMP original=method_getImplementation(m);
        IMP hook=imp_implementationWithBlock(^id(id cls,id renderer,id responder,BOOL ink,id entry){
            id result=((id(*)(id,SEL,id,id,BOOL,id))original)(cls,sel,renderer,responder,ink,entry);
            MirrorMenuTestTraceResult(sel,renderer,entry,responder,result);
            return result;
        });
        InstallHook(object_getClass(action),sel,m,hook);
    }
}