// Development-only: one opt-in candidate on a verified native player menu.
// Local states are not video preferences; no native business command is used.
static NSUInteger MirrorAttachProbeSelected;
static BOOL MirrorAttachProbeStates[2][5];
static char MirrorAttachProbeRelayKey;
static NSArray *MirrorMenuTestSchemaFields(Class cls);
static BOOL MirrorMenuTestScalar(id object,NSString *name,long long *value);
static NSString *MirrorAttachProbeName(NSUInteger variant){
    return variant<5?@[@"None",@"ABCSwitch",@"YTFormSwitchField",@"YTAutonavSwitch",@"Toggle renderer"][variant]:@"Unknown";
}
static void MirrorAttachProbeSelect(NSUInteger variant){
    if(variant>4)return;MirrorAttachProbeSelected=variant;
    MirrorMenuProbeAppend([NSString stringWithFormat:@"ATTACH selected %@",MirrorAttachProbeName(variant)]);
}
static BOOL MirrorAttachProbeSetOn(id control,BOOL on,BOOL animated){
    SEL sel=NSSelectorFromString(@"setOn:animated:");
    if(!MirrorMenuTestMethodMatches(class_getInstanceMethod([control class],sel),'v',"BB"))return NO;
    ((void(*)(id,SEL,BOOL,BOOL))objc_msgSend)(control,sel,on,animated);return YES;
}
static BOOL MirrorAttachProbeReadOn(id control,BOOL *on){
    long long value=0;if(!MirrorMenuTestScalar(control,@"isOn",&value))return NO;
    *on=value!=0;return YES;
}
@interface YTMirrorMenuSwitchRelay : NSObject <UIGestureRecognizerDelegate>
@property(nonatomic,weak) UIButton *row;
@property(nonatomic,weak) UIControl *control;
@property(nonatomic) NSUInteger kind;
@property(nonatomic) NSUInteger variant;
@property(nonatomic) BOOL direct;
@property(nonatomic) BOOL handled;
- (void)changed;
- (void)rowTapped;
- (void)formTitleTapped:(UITapGestureRecognizer *)gesture;
@end
@implementation YTMirrorMenuSwitchRelay
- (void)changed{
    if(self.handled)return;
    BOOL on=NO;
    if(!MirrorAttachProbeReadOn(self.control,&on))return;
    MirrorAttachProbeStates[self.kind-1][self.variant]=on;
    BOOL alreadyPending=self.direct;
    // Native dialog callbacks can run after sendActions returns. Keep this source
    // marker for the entire lifetime of this row, until its callback consumes it.
    self.direct=YES;
    MirrorMenuProbeAppend([NSString stringWithFormat:@"ATTACH direct %@ mode=%lu on=%d rowTargets=%lu pending=%d",
        MirrorAttachProbeName(self.variant),(unsigned long)self.kind,on,(unsigned long)self.row.allTargets.count,alreadyPending]);
    if(!alreadyPending){
        if(self.row.window && self.row.allTargets.count)
            [self.row sendActionsForControlEvents:UIControlEventTouchUpInside];
        else self.direct=NO;
    }
}
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)gesture shouldReceiveTouch:(UITouch *)touch{
    UIControl *control=self.control;
    if(!control || !gesture.view)return NO;
    for(UIView *v=touch.view;v;v=v.superview)if(v==control)return NO;
    CGPoint point=[touch locationInView:control];
    if(CGRectContainsPoint(control.bounds,point) || [control pointInside:point withEvent:nil])return NO;
    return YES;
}
- (void)formTitleTapped:(UITapGestureRecognizer *)gesture{
    if(gesture.state!=UIGestureRecognizerStateRecognized || self.handled || self.direct)return;
    MirrorMenuProbeAppend([NSString stringWithFormat:@"ATTACH form title mode=%lu rowTargets=%lu",(unsigned long)self.kind,(unsigned long)self.row.allTargets.count]);
    if(self.row.window && self.row.allTargets.count)
        [self.row sendActionsForControlEvents:UIControlEventTouchUpInside];
}
- (void)rowTapped{
    if(self.handled)return;self.handled=YES;
    BOOL *state=&MirrorAttachProbeStates[self.kind-1][self.variant];
    if(!self.direct){*state=!*state; if(self.control)MirrorAttachProbeSetOn(self.control,*state,YES);}
    MirrorMenuProbeAppend([NSString stringWithFormat:@"ATTACH callback %@ mode=%lu on=%d direct=%d",MirrorAttachProbeName(self.variant),(unsigned long)self.kind,*state,self.direct]);
}
@end

static BOOL MirrorAttachProbeFrameInit(Class cls){
    Method m=class_getInstanceMethod(cls,@selector(initWithFrame:));
    if(!m || method_getNumberOfArguments(m)!=3)return NO;
    char *ret=method_copyReturnType(m),*arg=method_copyArgumentType(m,2);
    BOOL ok=ret && ret[0]=='@' && arg && strcmp(arg,@encode(CGRect))==0;
    free(ret);free(arg);return ok;
}
static id MirrorAttachProbeControlAction(NSUInteger kind,NSUInteger variant){
    Class cls=NSClassFromString(MirrorAttachProbeName(variant));
    if(!cls || ![cls isSubclassOfClass:UIView.class])return nil;
    BOOL form=variant==2;
    UIView *sample=nil;SEL factory=NSSelectorFromString(@"switchControl");
    if(variant==3 && MirrorMenuTestMethodMatches(class_getClassMethod(cls,factory),'@',""))
        sample=((id(*)(id,SEL))objc_msgSend)(cls,factory);
    else if(MirrorAttachProbeFrameInit(cls))
        sample=[[cls alloc]initWithFrame:CGRectMake(0,0,form?260:40,form?48:24)];
    if(![sample isKindOfClass:UIView.class])return nil;
    UIControl *control=nil;
    if(form){
        SEL title=NSSelectorFromString(@"setTitle:");
        if(!MirrorMenuTestMethodMatches(class_getInstanceMethod(cls,title),'v',"@"))return nil;
        ((void(*)(id,SEL,id))objc_msgSend)(sample,title,@"Form switch test");
        id child=MirrorMenuTestGet(sample,@"switchControl");
        if([child isKindOfClass:UIControl.class])control=child;
    } else if([sample isKindOfClass:UIControl.class]) control=(UIControl *)sample;
    if(!control || !MirrorAttachProbeSetOn(control,MirrorAttachProbeStates[kind-1][variant],NO))return nil;

    Class actionClass=NSClassFromString(@"YTActionSheetAction");
    SEL make=NSSelectorFromString(@"actionWithTitle:currentValue:iconImage:accessibilityIdentifier:handler:");
    SEL dismiss=NSSelectorFromString(@"setShouldDismissOnAction:");
    if(!MirrorMenuTestMethodMatches(class_getClassMethod(actionClass,make),'@',"@@@@@") ||
       !MirrorMenuTestMethodMatches(class_getInstanceMethod(actionClass,dismiss),'v',"B"))return nil;
    YTMirrorMenuSwitchRelay *relay=[YTMirrorMenuSwitchRelay new];relay.kind=kind;relay.variant=variant;relay.control=control;
    void (^handler)(id)=[^(__unused id action){[relay rowTapped];} copy];
    NSString *title=form?@" ":variant==1?@"ABC switch test":@"Autonav switch test";
    id action=((id(*)(id,SEL,id,id,id,id,id))objc_msgSend)(actionClass,make,title,@"",
        form?nil:[UIImage systemImageNamed:@"checkmark.circle"],@"YTMirror.SwitchAttachTest",handler);
    id row=MirrorMenuTestRead(action,"_button");
    if(![action isKindOfClass:actionClass] || ![row isKindOfClass:UIButton.class])return nil;
    if(MirrorMenuTestInspectHandler(MirrorMenuTestRead(action,"_handler"))!=2)return nil;
    relay.row=row;
    // The presenter expects UIButton. Supply its verified standard row, then place
    // the real host control inside this newly created row only. No native row is edited.
    if(form){
        SEL bind=NSSelectorFromString(@"setToggleTarget:action:");
        if(!MirrorMenuTestMethodMatches(class_getInstanceMethod(cls,bind),'v',"@:"))return nil;
        ((void(*)(id,SEL,id,SEL))objc_msgSend)(sample,bind,relay,@selector(changed));
        UITapGestureRecognizer *titleTap=[[UITapGestureRecognizer alloc]initWithTarget:relay action:@selector(formTitleTapped:)];
        titleTap.delegate=relay;titleTap.cancelsTouchesInView=YES;titleTap.delaysTouchesBegan=NO;titleTap.delaysTouchesEnded=NO;
        [sample addGestureRecognizer:titleTap];
    }else [control addTarget:relay action:@selector(changed) forControlEvents:UIControlEventValueChanged];
    sample.translatesAutoresizingMaskIntoConstraints=NO;[row addSubview:sample];
    CGSize size=sample.intrinsicContentSize;
    NSMutableArray *constraints=[NSMutableArray arrayWithArray:@[[sample.centerYAnchor constraintEqualToAnchor:[row centerYAnchor]],
        [sample.trailingAnchor constraintEqualToAnchor:[row trailingAnchor] constant:-16]]];
    if(form){
        [constraints addObject:[sample.leadingAnchor constraintEqualToAnchor:[row leadingAnchor] constant:16]];
        [constraints addObject:[sample.heightAnchor constraintEqualToConstant:48]];
    }else{
        [constraints addObject:[sample.widthAnchor constraintEqualToConstant:(size.width>0 && size.width<100)?size.width:40]];
        [constraints addObject:[sample.heightAnchor constraintEqualToConstant:(size.height>0 && size.height<48)?size.height:24]];
    }
    [NSLayoutConstraint activateConstraints:constraints];
    objc_setAssociatedObject(action,&MirrorMenuTestAttachedKey,@(kind),OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    objc_setAssociatedObject(row,&MirrorAttachProbeRelayKey,relay,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    ((void(*)(id,SEL,BOOL))objc_msgSend)(action,dismiss,YES);
    MirrorMenuProbeAppend([NSString stringWithFormat:@"ATTACH prepared %@ row=%@ sample=%@ switch=%@ size=%@",MirrorAttachProbeName(variant),MirrorMenuProbeClass(row),MirrorMenuProbeClass(sample),MirrorMenuProbeClass(control),NSStringFromCGSize(size)]);
    return action;
}

static id MirrorAttachProbeField(Class cls,NSString *name){
    for(id field in MirrorMenuTestSchemaFields(cls))if([MirrorMenuTestGet(field,@"name") isEqualToString:name])return field;
    return nil;
}
static Class MirrorAttachProbeFieldClass(id field){
    if(!field)return Nil;
    for(NSString *n in @[@"msgClass",@"messageClass"]){
        SEL sel=NSSelectorFromString(n);Method m=class_getInstanceMethod([field class],sel);
        if(MirrorMenuTestMethodMatches(m,'#',""))return ((Class(*)(id,SEL))objc_msgSend)(field,sel);
    }
    return Nil;
}
static id MirrorAttachProbeMessage(Class cls){
    Class base=NSClassFromString(@"GPBMessage");
    if(!cls || !base || ![cls isSubclassOfClass:base])return nil;
    SEL factory=NSSelectorFromString(@"message");
    if(!MirrorMenuTestMethodMatches(class_getClassMethod(cls,factory),'@',""))return nil;
    return ((id(*)(id,SEL))objc_msgSend)(cls,factory);
}
static BOOL MirrorAttachProbeOwnField(id model,NSString *name,id value){
    if(!model || !MirrorAttachProbeField([model class],name))return NO;
    [model setValue:value forKey:name];
    id result=[model valueForKey:name];return result && [result isEqual:value];
}
static id MirrorAttachProbeText(id model,id field,NSString *text){
    Class cls=MirrorAttachProbeFieldClass(field);
    if(!cls){id value=[model valueForKey:@"defaultText"];cls=[value class];}
    if(!cls){MirrorMenuProbeAppend(@"ATTACH renderer defaultText message class unavailable");return nil;}
    id msg=MirrorAttachProbeMessage(cls);
    if(!msg)return nil;
    if(MirrorAttachProbeOwnField(msg,@"simpleText",text))return msg;
    id runs=MirrorAttachProbeField(cls,@"runs");
    if(!runs)runs=MirrorAttachProbeField(cls,@"runsArray");
    Class runClass=MirrorAttachProbeFieldClass(runs);
    id run=MirrorAttachProbeMessage(runClass);
    if(run && MirrorAttachProbeOwnField(run,@"text",text)){
        id array=[msg valueForKey:@"runsArray"];
        if([array respondsToSelector:@selector(addObject:)]){[array addObject:run];return msg;}
    }
    MirrorMenuProbeAppend([NSString stringWithFormat:@"ATTACH renderer title not constructed class=%@",NSStringFromClass(cls)]);
    return nil;
}
// Factory button is a detached local specimen, not an existing host menu item.
// Log its target/selector structure, then remove all factory-created invocations
// so we never exercise a service endpoint or entity callback in the renderer test.
static BOOL MirrorAttachProbeClearRendererTargets(UIButton *button,UIControl *__autoreleasing *foundSwitch) {
    if(!button || button.window || button.superview){MirrorMenuProbeAppend(@"ATTACH renderer not detached; unavailable");return NO;}
    NSMutableArray<UIView *> *queue=[NSMutableArray arrayWithObject:button];
    Class abc=NSClassFromString(@"ABCSwitch");NSUInteger visited=0;
    while(queue.count && visited++<64){
        UIView *v=queue.firstObject;[queue removeObjectAtIndex:0];
        MirrorMenuProbeAppend([NSString stringWithFormat:@"ATTACH renderer view=%@ gestures=%lu",MirrorMenuProbeClass(v),(unsigned long)v.gestureRecognizers.count]);
        if([v isKindOfClass:UIControl.class]){
            UIControl *c=(UIControl *)v;UIControlEvents events=c.allControlEvents;
            for(id target in c.allTargets){
                BOOL responderChain=target==NSNull.null;
                for(NSUInteger bit=0;bit<32;bit++){
                    UIControlEvents event=(UIControlEvents)(1UL<<bit);if(!(events&event))continue;
                    NSArray *actions=[c actionsForTarget:responderChain?nil:target forControlEvent:event];
                    if(actions.count)MirrorMenuProbeAppend([NSString stringWithFormat:@"  ATTACH renderer target=%@ event=%lu selectors=%@",
                        responderChain?@"responder chain":MirrorMenuProbeClass(target),(unsigned long)event,[actions componentsJoinedByString:@","]]);
                }
            }
            [c removeTarget:nil action:NULL forControlEvents:UIControlEventAllEvents];
            if(c.allTargets.count || c.allControlEvents){MirrorMenuProbeAppend(@"ATTACH renderer target cleanup incomplete");return NO;}
            if(c!=button && ((abc && [c isKindOfClass:abc]) || [c isKindOfClass:UISwitch.class])){
                if(*foundSwitch && *foundSwitch!=c){MirrorMenuProbeAppend(@"ATTACH renderer multiple switches; unavailable");return NO;}
                *foundSwitch=c;MirrorMenuProbeAppend([NSString stringWithFormat:@"ATTACH renderer native switch=%@",MirrorMenuProbeClass(c)]);
            }
        }
        // Existing gestures may have been wired to the factory's original action.
        // Do not carry them into a local-only test. The native presenter can attach
        // its standard row gestures again when presenting the replacement action.
        for(UIGestureRecognizer *g in v.gestureRecognizers.copy)[v removeGestureRecognizer:g];
        [queue addObjectsFromArray:v.subviews];
    }
    if(queue.count){MirrorMenuProbeAppend(@"ATTACH renderer audit exceeded view bound");return NO;}
    return YES;
}
static id MirrorAttachProbeRendererAction(id menu,id entry,id responder,NSUInteger kind){
    Class cls=NSClassFromString(@"YTIToggleMenuServiceItemRenderer");
    id model=MirrorAttachProbeMessage(cls);if(!model){MirrorMenuProbeAppend(@"ATTACH renderer message unavailable");return nil;}
    id text=MirrorAttachProbeText(model,MirrorAttachProbeField(cls,@"defaultText"),@"Renderer switch test");
    if(!text || !MirrorAttachProbeOwnField(model,@"defaultText",text)){MirrorMenuProbeAppend(@"ATTACH renderer defaultText rejected");return nil;}
    BOOL state=MirrorAttachProbeStates[kind-1][4];
    if(!MirrorAttachProbeOwnField(model,@"toggledText",text) ||
       !MirrorAttachProbeOwnField(model,@"isToggled",@(state)) ||
       !MirrorAttachProbeOwnField(model,@"hasToggleSwitch",@YES)){MirrorMenuProbeAppend(@"ATTACH renderer local fields rejected");return nil;}
    // Local model only. No service endpoint, entity key, request or logging payload.
    SEL factory=NSSelectorFromString(@"toggleMenuItemWithServiceItemRenderer:entry:firstResponder:");
    if(!MirrorMenuTestMethodMatches(class_getInstanceMethod([menu class],factory),'@',"@@@"))return nil;
    MirrorMenuProbeAppend(@"ATTACH renderer model ready; invoking native factory without endpoints");
    id action=((id(*)(id,SEL,id,id,id))objc_msgSend)(menu,factory,model,entry,responder);
    Class actionClass=NSClassFromString(@"YTActionSheetAction");
    if(![action isKindOfClass:actionClass]){MirrorMenuProbeAppend(@"ATTACH renderer factory returned no action");return nil;}
    id button=MirrorMenuTestRead(action,"_button");
    if(![button isKindOfClass:UIButton.class])return nil;
    MirrorMenuProbeAppend([NSString stringWithFormat:@"ATTACH renderer factory row=%@ targets=%lu",MirrorMenuProbeClass(button),(unsigned long)((UIButton *)button).allTargets.count]);
    // Rewrap the detached factory button using the native action factory. Keep
    // the original action/handler unexecuted; do not forward any service callback.
    UIControl *localSwitch=nil;
    if(!MirrorAttachProbeClearRendererTargets(button,&localSwitch))return nil;
    long long style=0;
    SEL wrap=NSSelectorFromString(@"actionWithButton:style:handler:"),dismiss=NSSelectorFromString(@"setShouldDismissOnAction:");
    if(!MirrorMenuTestScalar(action,@"style",&style) ||
       !MirrorMenuTestMethodMatches(class_getClassMethod(actionClass,wrap),'@',"@q@") ||
       !MirrorMenuTestMethodMatches(class_getInstanceMethod(actionClass,dismiss),'v',"B")){
        MirrorMenuProbeAppend(@"ATTACH renderer safe wrapper API unavailable");return nil;
    }
    YTMirrorMenuSwitchRelay *relay=[YTMirrorMenuSwitchRelay new];relay.kind=kind;relay.variant=4;relay.row=button;relay.control=localSwitch;
    void (^handler)(id)=[^(__unused id a){[relay rowTapped];} copy];
    id localAction=((id(*)(id,SEL,id,NSInteger,id))objc_msgSend)(actionClass,wrap,button,(NSInteger)style,handler);
    if(![localAction isKindOfClass:actionClass] || MirrorMenuTestRead(localAction,"_button")!=button ||
       MirrorMenuTestRead(localAction,"_handler")!=handler ||
       MirrorMenuTestInspectHandler(MirrorMenuTestRead(localAction,"_handler"))!=2){
        MirrorMenuProbeAppend(@"ATTACH renderer local wrapper verification failed");return nil;
    }
    // Audit again if the wrapper added handlers of its own; only the presenter
    // may wire this detached row later. The local action is the single callback.
    UIControl *verifiedSwitch=nil;
    if(!MirrorAttachProbeClearRendererTargets(button,&verifiedSwitch) || verifiedSwitch!=localSwitch)return nil;
    if(localSwitch){
        if(!MirrorAttachProbeSetOn(localSwitch,state,NO))return nil;
        [localSwitch addTarget:relay action:@selector(changed) forControlEvents:UIControlEventValueChanged];
    }
    ((void(*)(id,SEL,BOOL))objc_msgSend)(localAction,dismiss,YES);
    objc_setAssociatedObject(localAction,&MirrorMenuTestAttachedKey,@(kind),OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    objc_setAssociatedObject(button,&MirrorAttachProbeRelayKey,relay,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    MirrorMenuProbeAppend([NSString stringWithFormat:@"ATTACH renderer prepared row=%@ local switch=%@ local callback installed",
        MirrorMenuProbeClass(button),MirrorMenuProbeClass(localSwitch)]);
    action=localAction;
    return action;
}
static id MirrorAttachProbeMake(id menu,id entry,id responder,NSUInteger kind){
    NSUInteger v=MirrorAttachProbeSelected;if(!v || v>4)return nil;
    @try{
        id action=v==4?MirrorAttachProbeRendererAction(menu,entry,responder,kind):MirrorAttachProbeControlAction(kind,v);
        MirrorMenuProbeAppend([NSString stringWithFormat:@"ATTACH %@ result=%@",MirrorAttachProbeName(v),action?@"ready":@"unavailable"]);
        return action;
    }@catch(__unused NSException *e){MirrorMenuProbeAppend([NSString stringWithFormat:@"ATTACH %@ exception; original test retained",MirrorAttachProbeName(v)]);return nil;}
}