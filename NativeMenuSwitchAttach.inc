// Development only: ordinary UIKit switch, using the verified native menu row.
// No host switch classes, theme overrides, or playback/memory changes.
static BOOL MirrorUIKitSwitchState[2];
static char MirrorUIKitRelayKey;
@interface YTMirrorUIKitMenuRelay : NSObject
@property(nonatomic,weak) UIButton *row;
@property(nonatomic,weak) UISwitch *control;
@property(nonatomic) NSUInteger kind;
@property(nonatomic) BOOL direct;
@property(nonatomic) BOOL handled;
- (void)changed;
- (void)rowTapped;
@end
@implementation YTMirrorUIKitMenuRelay
- (void)changed{
    if(self.handled || !self.control)return;
    MirrorUIKitSwitchState[self.kind-1]=self.control.on;
    BOOL pending=self.direct;self.direct=YES;
    MirrorMenuProbeAppend([NSString stringWithFormat:@"UIKIT direct mode=%lu on=%d targets=%lu pending=%d",
        (unsigned long)self.kind,self.control.on,(unsigned long)self.row.allTargets.count,pending]);
    if(!pending){
        if(self.row.window && self.row.allTargets.count)[self.row sendActionsForControlEvents:UIControlEventTouchUpInside];
        else self.direct=NO;
    }
}
- (void)rowTapped{
    if(self.handled)return;self.handled=YES;
    BOOL *state=&MirrorUIKitSwitchState[self.kind-1];
    if(!self.direct){*state=!*state;[self.control setOn:*state animated:YES];}
    MirrorMenuProbeAppend([NSString stringWithFormat:@"UIKIT callback mode=%lu on=%d direct=%d",(unsigned long)self.kind,*state,self.direct]);
}
@end
static id MirrorAttachProbeMake(NSUInteger kind){
    @try{
        if(kind<1 || kind>2)return nil;
        Class cls=NSClassFromString(@"YTActionSheetAction");
        SEL make=NSSelectorFromString(@"actionWithTitle:currentValue:iconImage:accessibilityIdentifier:handler:");
        SEL dismiss=NSSelectorFromString(@"setShouldDismissOnAction:");
        if(!MirrorMenuTestMethodMatches(class_getClassMethod(cls,make),'@',"@@@@@") ||
           !MirrorMenuTestMethodMatches(class_getInstanceMethod(cls,dismiss),'v',"B"))return nil;
        UISwitch *sample=[[UISwitch alloc]initWithFrame:CGRectZero];[sample setOn:MirrorUIKitSwitchState[kind-1] animated:NO];
        YTMirrorUIKitMenuRelay *relay=[YTMirrorUIKitMenuRelay new];relay.kind=kind;relay.control=sample;
        void (^handler)(id)=[^(__unused id action){[relay rowTapped];} copy];
        id action=((id(*)(id,SEL,id,id,id,id,id))objc_msgSend)(cls,make,@"iOS switch test",@"",
            [UIImage systemImageNamed:@"checkmark.circle"],@"YTMirror.UIKitSwitchTest",handler);
        id row=MirrorMenuTestRead(action,"_button");
        if(![action isKindOfClass:cls] || ![row isKindOfClass:UIButton.class] ||
            MirrorMenuTestInspectHandler(MirrorMenuTestRead(action,"_handler"))!=2)return nil;
        relay.row=row;
        sample.translatesAutoresizingMaskIntoConstraints=NO;[row addSubview:sample];
        // Use the system's intrinsic dimensions and default appearance.
        [NSLayoutConstraint activateConstraints:@[[sample.centerYAnchor constraintEqualToAnchor:[row centerYAnchor]],
            [sample.trailingAnchor constraintEqualToAnchor:[row trailingAnchor] constant:-16]]];
        [sample addTarget:relay action:@selector(changed) forControlEvents:UIControlEventValueChanged];
        objc_setAssociatedObject(action,&MirrorMenuTestAttachedKey,@(kind),OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        objc_setAssociatedObject(row,&MirrorUIKitRelayKey,relay,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        ((void(*)(id,SEL,BOOL))objc_msgSend)(action,dismiss,YES);
        MirrorMenuProbeAppend([NSString stringWithFormat:@"UIKIT prepared mode=%lu row=%@ intrinsic=%@ on=%d",
            (unsigned long)kind,MirrorMenuProbeClass(row),NSStringFromCGSize(sample.intrinsicContentSize),sample.on]);
        return action;
    }@catch(__unused NSException *error){MirrorMenuProbeAppend(@"UIKIT creation interrupted; original test retained");return nil;}
}