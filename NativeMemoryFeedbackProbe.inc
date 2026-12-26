// Temporary, passive, scoped diagnostics. No native state is forced by this probe.
@interface YTMirrorFeedbackProbeTarget : NSObject
@property(nonatomic,weak) YTMirrorNativeRow *row;
@property(nonatomic,weak) id controller;
@property(nonatomic,copy) NSString *role;
@end
@implementation YTMirrorFeedbackProbeTarget
@end
static NSMapTable *MirrorFeedbackProbeTargets;
static NSMutableSet<NSString *> *MirrorFeedbackProbeHooks;
static NSMutableSet<NSString *> *MirrorFeedbackProbeInventories;
static __weak YTMirrorNativeRow *MirrorFeedbackProbeActiveRow;
static CFTimeInterval MirrorFeedbackProbeUntil;
static NSUInteger MirrorFeedbackProbeLines;
static BOOL MirrorFeedbackProbeReading;
static char MirrorFeedbackProbeGestureKey,MirrorFeedbackProbeRowKey;
static void MirrorFeedbackProbeLog(NSString *line){
    if(MirrorFeedbackProbeLines++<180)MirrorMenuLogEvent([@"FEEDBACK " stringByAppendingString:line]);
}
static BOOL MirrorFeedbackProbeValid(YTMirrorFeedbackProbeTarget *target){
    YTMirrorNativeRow *row=target.row;
    return NSThread.isMainThread && row && row.cell.window && MirrorGridIsCurrent(row) &&
        !MirrorSelectionState(row.settings).selecting;
}
static void MirrorFeedbackProbeRemember(id object,YTMirrorFeedbackProbeTarget *target){
    if(object && target)[MirrorFeedbackProbeTargets setObject:target forKey:object];
}
static NSString *MirrorFeedbackProbeColor(UIColor *color){
    CGFloat r=0,g=0,b=0,a=0,w=0;
    if([color getRed:&r green:&g blue:&b alpha:&a])return [NSString stringWithFormat:@"%.2f/%.2f/%.2f/%.2f",r,g,b,a];
    if([color getWhite:&w alpha:&a])return [NSString stringWithFormat:@"white %.2f/%.2f",w,a];
    return color?MirrorMenuClass(color):@"nil";
}
static void MirrorFeedbackProbeSnapshot(YTMirrorFeedbackProbeTarget *target,NSString *stage){
    if(MirrorFeedbackProbeReading || MirrorFeedbackProbeLines>=180 || !MirrorFeedbackProbeValid(target))return;
    MirrorFeedbackProbeReading=YES;
    @try{
        id controller=target.controller;
        id raw=Get(controller,@"touchFeedbackView");
        UIView *view=[raw isKindOfClass:UIView.class]?raw:nil;
        id gesture=MirrorReadObjectIvar(controller,"_gestureRecognizer");
        MirrorFeedbackProbeRemember(view,target);MirrorFeedbackProbeRemember(gesture,target);
        CGRect relative=view.superview?[view convertRect:view.bounds toView:target.row.cell]:CGRectZero;
        CALayer *presentation=view.layer.presentationLayer;
        MirrorFeedbackProbeLog([NSString stringWithFormat:@"%@ %@ controller=%@ view=%@ parent=%@ frame=%@ cellRect=%@ bounds=%@ hidden=%d alpha=%.2f layer=%.2f presentation=%.2f bg=%@ children=%lu gesture=%ld",
            target.role,stage,MirrorMenuClass(controller),MirrorMenuClass(view),MirrorMenuClass(view.superview),
            NSStringFromCGRect(view.frame),NSStringFromCGRect(relative),NSStringFromCGRect(view.bounds),
            view.hidden,view.alpha,view.layer.opacity,presentation?presentation.opacity:-1,
            MirrorFeedbackProbeColor(view.backgroundColor),(unsigned long)view.subviews.count,
            [gesture isKindOfClass:UIGestureRecognizer.class]?(long)((UIGestureRecognizer *)gesture).state:-1L]);
    } @catch(__unused NSException *e){MirrorFeedbackProbeLog(@"snapshot exception");}
    @finally{MirrorFeedbackProbeReading=NO;}
}
static BOOL MirrorFeedbackProbeStarts(NSString *name){
    NSString *lower=name.lowercaseString;
    if([lower containsString:@"touchesbegan"] || [lower containsString:@"touchesended"] || [lower containsString:@"touchescancelled"])return YES;
    if(([lower containsString:@"gesture"] || [lower containsString:@"touch"]) &&
       ([lower containsString:@"handle"] || [lower containsString:@"begin"] || [lower containsString:@"end"] || [lower containsString:@"cancel"] || [lower containsString:@"did"] || [lower containsString:@"action"]))return YES;
    if([lower containsString:@"feedback"] && ([lower containsString:@"show"] || [lower containsString:@"hide"] || [lower containsString:@"visible"] || [lower containsString:@"highlight"]))return YES;
    return NO;
}
static YTMirrorFeedbackProbeTarget *MirrorFeedbackProbeBefore(id receiver,SEL sel){
    if(MirrorFeedbackProbeReading || MirrorFeedbackProbeLines>=180 || !NSThread.isMainThread)return nil;
    YTMirrorFeedbackProbeTarget *target=[MirrorFeedbackProbeTargets objectForKey:receiver];
    if(!MirrorFeedbackProbeValid(target))return nil;
    NSString *name=NSStringFromSelector(sel);
    BOOL starts=MirrorFeedbackProbeStarts(name);
    if(starts){MirrorFeedbackProbeActiveRow=target.row;MirrorFeedbackProbeUntil=CACurrentMediaTime()+1.5;}
    if(MirrorFeedbackProbeActiveRow!=target.row || CACurrentMediaTime()>MirrorFeedbackProbeUntil)return nil;
    MirrorFeedbackProbeSnapshot(target,[@"before " stringByAppendingString:name]);
    return target;
}
static void MirrorFeedbackProbeAfter(YTMirrorFeedbackProbeTarget *target,SEL sel){
    if(!target)return;
    NSString *name=NSStringFromSelector(sel);
    MirrorFeedbackProbeSnapshot(target,[@"after " stringByAppendingString:name]);
    if([name isEqualToString:@"touchesEnded:withEvent:"] || [name isEqualToString:@"touchesCancelled:withEvent:"]){
        // One bounded post-animation sample, triggered by the existing touch event.
        __weak YTMirrorFeedbackProbeTarget *weak=target;
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(.35*NSEC_PER_SEC)),dispatch_get_main_queue(),^{
            YTMirrorFeedbackProbeTarget *current=weak;
            if(current)MirrorFeedbackProbeSnapshot(current,@"after release animation");
        });
    }
}
static BOOL MirrorFeedbackProbeType(Method m,unsigned index,const char *type){
    char *value=method_copyArgumentType(m,index);
    BOOL equal=value && !strcmp(value,type);free(value);return equal;
}
static char MirrorFeedbackProbeArg(Method m,unsigned index){
    char *value=method_copyArgumentType(m,index);char result=value?value[0]:0;free(value);return result;
}
static BOOL MirrorFeedbackProbeBool(char c){return c==@encode(BOOL)[0];}
static void MirrorFeedbackProbeHook(Class cls,SEL sel){
    if(!cls || !sel)return;
    NSString *key=[NSString stringWithFormat:@"%@/%@",NSStringFromClass(cls),NSStringFromSelector(sel)];
    if([MirrorFeedbackProbeHooks containsObject:key])return;
    Method m=class_getInstanceMethod(cls,sel);
    if(!m)return;
    char *result=method_copyReturnType(m);BOOL isVoid=result && result[0]=='v';free(result);
    if(!isVoid)return;
    unsigned n=method_getNumberOfArguments(m);
    IMP orig=method_getImplementation(m),hook=NULL;
    char a=n>2?MirrorFeedbackProbeArg(m,2):0,b=n>3?MirrorFeedbackProbeArg(m,3):0;
    if(n==2)hook=imp_implementationWithBlock(^(id x){
        YTMirrorFeedbackProbeTarget *t=MirrorFeedbackProbeBefore(x,sel);
        ((void(*)(id,SEL))orig)(x,sel);MirrorFeedbackProbeAfter(t,sel);
    });
    else if(n==3 && a=='@')hook=imp_implementationWithBlock(^(id x,id v){
        YTMirrorFeedbackProbeTarget *t=MirrorFeedbackProbeBefore(x,sel);
        ((void(*)(id,SEL,id))orig)(x,sel,v);MirrorFeedbackProbeAfter(t,sel);
    });
    else if(n==3 && MirrorFeedbackProbeBool(a))hook=imp_implementationWithBlock(^(id x,BOOL v){
        YTMirrorFeedbackProbeTarget *t=MirrorFeedbackProbeBefore(x,sel);
        if(t)MirrorFeedbackProbeLog([NSString stringWithFormat:@"arg %@=%d",NSStringFromSelector(sel),v]);
        ((void(*)(id,SEL,BOOL))orig)(x,sel,v);MirrorFeedbackProbeAfter(t,sel);
    });
    else if(n==3 && MirrorFeedbackProbeType(m,2,@encode(CGFloat)))hook=imp_implementationWithBlock(^(id x,CGFloat v){
        YTMirrorFeedbackProbeTarget *t=MirrorFeedbackProbeBefore(x,sel);
        ((void(*)(id,SEL,CGFloat))orig)(x,sel,v);MirrorFeedbackProbeAfter(t,sel);
    });
    else if(n==3 && MirrorFeedbackProbeType(m,2,@encode(CGRect)))hook=imp_implementationWithBlock(^(id x,CGRect v){
        YTMirrorFeedbackProbeTarget *t=MirrorFeedbackProbeBefore(x,sel);
        ((void(*)(id,SEL,CGRect))orig)(x,sel,v);MirrorFeedbackProbeAfter(t,sel);
    });
    else if(n==3 && MirrorFeedbackProbeType(m,2,@encode(CGPoint)))hook=imp_implementationWithBlock(^(id x,CGPoint v){
        YTMirrorFeedbackProbeTarget *t=MirrorFeedbackProbeBefore(x,sel);
        ((void(*)(id,SEL,CGPoint))orig)(x,sel,v);MirrorFeedbackProbeAfter(t,sel);
    });
    else if(n==3 && MirrorFeedbackProbeType(m,2,@encode(UIEdgeInsets)))hook=imp_implementationWithBlock(^(id x,UIEdgeInsets v){
        YTMirrorFeedbackProbeTarget *t=MirrorFeedbackProbeBefore(x,sel);
        ((void(*)(id,SEL,UIEdgeInsets))orig)(x,sel,v);MirrorFeedbackProbeAfter(t,sel);
    });
    else if(n==4 && a=='@' && b=='@')hook=imp_implementationWithBlock(^(id x,id v,id w){
        YTMirrorFeedbackProbeTarget *t=MirrorFeedbackProbeBefore(x,sel);
        ((void(*)(id,SEL,id,id))orig)(x,sel,v,w);MirrorFeedbackProbeAfter(t,sel);
    });
    else if(n==4 && MirrorFeedbackProbeBool(a) && MirrorFeedbackProbeBool(b))hook=imp_implementationWithBlock(^(id x,BOOL v,BOOL w){
        YTMirrorFeedbackProbeTarget *t=MirrorFeedbackProbeBefore(x,sel);
        if(t)MirrorFeedbackProbeLog([NSString stringWithFormat:@"args %@=%d/%d",NSStringFromSelector(sel),v,w]);
        ((void(*)(id,SEL,BOOL,BOOL))orig)(x,sel,v,w);MirrorFeedbackProbeAfter(t,sel);
    });
    else if(n==4 && a=='@' && MirrorFeedbackProbeBool(b))hook=imp_implementationWithBlock(^(id x,id v,BOOL w){
        YTMirrorFeedbackProbeTarget *t=MirrorFeedbackProbeBefore(x,sel);
        ((void(*)(id,SEL,id,BOOL))orig)(x,sel,v,w);MirrorFeedbackProbeAfter(t,sel);
    });
    else if(n==4 && MirrorFeedbackProbeBool(a) && b=='@')hook=imp_implementationWithBlock(^(id x,BOOL v,id w){
        YTMirrorFeedbackProbeTarget *t=MirrorFeedbackProbeBefore(x,sel);
        ((void(*)(id,SEL,BOOL,id))orig)(x,sel,v,w);MirrorFeedbackProbeAfter(t,sel);
    });
    else if(n==3 && MirrorFeedbackProbeType(m,2,@encode(NSInteger)))hook=imp_implementationWithBlock(^(id x,NSInteger v){
        YTMirrorFeedbackProbeTarget *t=MirrorFeedbackProbeBefore(x,sel);
        if(t)MirrorFeedbackProbeLog([NSString stringWithFormat:@"arg %@=%ld",NSStringFromSelector(sel),(long)v]);
        ((void(*)(id,SEL,NSInteger))orig)(x,sel,v);MirrorFeedbackProbeAfter(t,sel);
    });
    else if(n==3 && MirrorFeedbackProbeType(m,2,@encode(NSUInteger)))hook=imp_implementationWithBlock(^(id x,NSUInteger v){
        YTMirrorFeedbackProbeTarget *t=MirrorFeedbackProbeBefore(x,sel);
        ((void(*)(id,SEL,NSUInteger))orig)(x,sel,v);MirrorFeedbackProbeAfter(t,sel);
    });
    else if(n==4 && MirrorFeedbackProbeBool(a) && MirrorFeedbackProbeType(m,3,@encode(CGFloat)))hook=imp_implementationWithBlock(^(id x,BOOL v,CGFloat w){
        YTMirrorFeedbackProbeTarget *t=MirrorFeedbackProbeBefore(x,sel);
        if(t)MirrorFeedbackProbeLog([NSString stringWithFormat:@"args %@=%d/%.3f",NSStringFromSelector(sel),v,w]);
        ((void(*)(id,SEL,BOOL,CGFloat))orig)(x,sel,v,w);MirrorFeedbackProbeAfter(t,sel);
    });
    else if(n==4 && MirrorFeedbackProbeType(m,2,@encode(CGFloat)) && MirrorFeedbackProbeBool(b))hook=imp_implementationWithBlock(^(id x,CGFloat v,BOOL w){
        YTMirrorFeedbackProbeTarget *t=MirrorFeedbackProbeBefore(x,sel);
        ((void(*)(id,SEL,CGFloat,BOOL))orig)(x,sel,v,w);MirrorFeedbackProbeAfter(t,sel);
    });
    if(!hook)return;
    InstallHook(cls,sel,m,hook);[MirrorFeedbackProbeHooks addObject:key];
}
static BOOL MirrorFeedbackProbeRelevant(NSString *name){
    NSString *lower=name.lowercaseString;
    for(NSString *part in @[@"feedback",@"highlight",@"touch",@"gesture",@"show",@"hide",@"visible",@"animate",@"attach",@"detach",@"layout",@"reset",@"color"]){
        if([lower containsString:part])return YES;
    }
    return NO;
}
static void MirrorFeedbackProbeInventory(Class cls,BOOL controller){
    if(!cls)return;
    NSString *name=NSStringFromClass(cls);
    if([MirrorFeedbackProbeInventories containsObject:name])return;
    [MirrorFeedbackProbeInventories addObject:name];
    unsigned count=0;Method *methods=class_copyMethodList(cls,&count);
    NSMutableArray *inventory=[NSMutableArray array];
    for(unsigned i=0;i<count;i++){
        Method m=methods[i];SEL sel=method_getName(m);NSString *n=NSStringFromSelector(sel);
        const char *encoding=method_getTypeEncoding(m);
        [inventory addObject:[NSString stringWithFormat:@"%@ [%s]",n,encoding?encoding:"?"]];
        if(controller && MirrorFeedbackProbeRelevant(n) && ![n hasPrefix:@"init"] && ![n isEqualToString:@"dealloc"])
            MirrorFeedbackProbeHook(cls,sel);
    }
    free(methods);
    MirrorFeedbackProbeLog([NSString stringWithFormat:@"INVENTORY %@ superclass=%@ methods=%@",name,NSStringFromClass(class_getSuperclass(cls)),[inventory componentsJoinedByString:@"; "]]);
    if(controller)MirrorFeedbackProbeLog([NSString stringWithFormat:@"INSTALLED %@ %@",name,[[MirrorFeedbackProbeHooks allObjects] componentsJoinedByString:@"; "]]);
}
@interface YTMirrorFeedbackGestureObserver : NSObject
- (void)changed:(UIGestureRecognizer *)gesture;
@end
@implementation YTMirrorFeedbackGestureObserver
- (void)changed:(UIGestureRecognizer *)gesture{
    YTMirrorFeedbackProbeTarget *target=[MirrorFeedbackProbeTargets objectForKey:gesture];
    if(!MirrorFeedbackProbeValid(target) || MirrorFeedbackProbeLines>=180)return;
    MirrorFeedbackProbeActiveRow=target.row;MirrorFeedbackProbeUntil=CACurrentMediaTime()+1.5;
    MirrorFeedbackProbeSnapshot(target,[NSString stringWithFormat:@"gesture target state=%ld",(long)gesture.state]);
}
@end
static void MirrorFeedbackProbeObserve(YTMirrorNativeRow *row){
    if(!row || MirrorSelectionState(row.settings).selecting || !MirrorGridIsCurrent(row) || !row.cell.window || MirrorFeedbackProbeLines>=180)return;
    NSUInteger attempts=[objc_getAssociatedObject(row,&MirrorFeedbackProbeRowKey) unsignedIntegerValue];
    if(attempts>=4)return;
    objc_setAssociatedObject(row,&MirrorFeedbackProbeRowKey,@(attempts+1),OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    BOOL registered=NO;
    if(!MirrorFeedbackProbeTargets){
        MirrorFeedbackProbeTargets=[NSMapTable weakToStrongObjectsMapTable];
        MirrorFeedbackProbeHooks=[NSMutableSet set];MirrorFeedbackProbeInventories=[NSMutableSet set];
    }
    static YTMirrorFeedbackGestureObserver *observer;
    if(!observer)observer=[YTMirrorFeedbackGestureObserver new];
    for(NSNumber *kind in @[@0,@1]){
        UIView *owner=kind.boolValue?row.cell:row.grid;
        id controller=MirrorReadObjectIvar(owner,"_touchFeedbackController");
        Class expected=NSClassFromString(@"YTTouchFeedbackController");
        if(!expected || ![controller isKindOfClass:expected])continue;
        YTMirrorFeedbackProbeTarget *target=[MirrorFeedbackProbeTargets objectForKey:controller];
        if(!target || target.row!=row){
            target=[YTMirrorFeedbackProbeTarget new];target.row=row;target.controller=controller;target.role=kind.boolValue?@"cell":@"grid";
            MirrorFeedbackProbeRemember(controller,target);
            id recognizer=MirrorReadObjectIvar(controller,"_gestureRecognizer");
            MirrorFeedbackProbeLog([NSString stringWithFormat:@"REGISTER role=%@ ctrl=%@ gesture=%@",target.role,MirrorMenuClass(controller),MirrorMenuClass(recognizer)]);
            MirrorFeedbackProbeSnapshot(target,@"registered");
        }
        MirrorFeedbackProbeInventory(expected,YES);
        MirrorFeedbackProbeInventory([controller class],YES);
        id view=Get(controller,@"touchFeedbackView");
        Class feedbackClass=NSClassFromString(@"YTTouchFeedbackView");
        if(feedbackClass && [view isKindOfClass:feedbackClass]){
            MirrorFeedbackProbeRemember(view,target);MirrorFeedbackProbeInventory([view class],NO);
            for(NSString *name in @[@"didMoveToSuperview",@"didMoveToWindow",@"setHidden:",@"setAlpha:",@"setFrame:",@"setBounds:",@"setBackgroundColor:",@"setCustomCornerRadius:"])
                MirrorFeedbackProbeHook([view class],NSSelectorFromString(name));
        }
        id gesture=MirrorReadObjectIvar(controller,"_gestureRecognizer");
        Class gestureClass=NSClassFromString(@"YTTouchFeedbackGestureRecognizer");
        if(gestureClass && [gesture isKindOfClass:gestureClass] && [gesture isKindOfClass:UIGestureRecognizer.class]){
            registered=YES;MirrorFeedbackProbeRemember(gesture,target);MirrorFeedbackProbeInventory([gesture class],NO);
            for(NSString *name in @[@"touchesBegan:withEvent:",@"touchesMoved:withEvent:",@"touchesEnded:withEvent:",@"touchesCancelled:withEvent:",@"reset"])
                MirrorFeedbackProbeHook([gesture class],NSSelectorFromString(name));
            if(!objc_getAssociatedObject(gesture,&MirrorFeedbackProbeGestureKey)){
                [(UIGestureRecognizer *)gesture addTarget:observer action:@selector(changed:)];
                objc_setAssociatedObject(gesture,&MirrorFeedbackProbeGestureKey,@YES,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
            }
        }
    }
    if(registered)objc_setAssociatedObject(row,&MirrorFeedbackProbeRowKey,@4,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
