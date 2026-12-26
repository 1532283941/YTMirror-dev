// Development integration: the previously verified action factory and UISwitch.
// Use the action factory native title/image and system switch; native presentation and dismissal remain intact.
#include <string.h>
static char MirrorMenuActionKey,MirrorMenuRelayKey,MirrorMenuExportKey;
static __weak UIView *MirrorMenuGear;
static CFAbsoluteTime MirrorMenuGearUntil;
static NSMutableString *MirrorMenuLog;
static void MirrorMenuLogEvent(NSString *line) {
    if(!NSThread.isMainThread)return;
    if(!MirrorMenuLog)MirrorMenuLog=[NSMutableString stringWithFormat:@"YTMirror 0.4.82-dev | %@ | iOS %@\n",
        [NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleShortVersionString"],UIDevice.currentDevice.systemVersion];
    if(MirrorMenuLog.length<64000)[MirrorMenuLog appendFormat:@"%.3f %@\n",CACurrentMediaTime(),line];
}
static NSString *MirrorMenuClass(id value){return value?NSStringFromClass([value class]):@"nil";}
static BOOL MirrorMenuABI(Method m,char result,const char *args){
    if(!m || method_getNumberOfArguments(m)!=strlen(args)+2)return NO;
    char *r=method_copyReturnType(m);BOOL ok=r && r[0]==result;free(r);
    for(unsigned i=0;ok && args[i];i++){char *a=method_copyArgumentType(m,i+2);ok=a && a[0]==args[i];free(a);}
    return ok;
}
static id MirrorMenuRead(id value,const char *name){
    if(!value)return nil;
    Ivar ivar=class_getInstanceVariable([value class],name);
    const char *t=ivar?ivar_getTypeEncoding(ivar):NULL;
    return t && t[0]=='@'?object_getIvar(value,ivar):nil;
}
static BOOL MirrorMenuAncestor(UIView *view,NSString *name){
    Class cls=NSClassFromString(name);
    if(!cls)return NO;
    for(UIView *v=view;v;v=v.superview)if([v isKindOfClass:cls])return YES;
    return NO;
}
static NSString *MirrorMenuLabel(UIView *view){
    NSString *t=nil;
    if([view isKindOfClass:UIButton.class])t=((UIButton *)view).currentTitle;
    if(!t.length)t=view.accessibilityLabel;
    return t?:@"";
}
static UIViewController *MirrorMenuVisibleReel(UIWindow *window,UIView *source) {
    UIViewController *direct=ShortsRootForView(source);
    if(direct.viewIfLoaded.window==window && IsShortsRoot(direct))return direct;
    if(!window.rootViewController)return nil;
    NSMutableArray<UIViewController *> *queue=[NSMutableArray arrayWithObject:window.rootViewController];
    NSHashTable *seen=[NSHashTable hashTableWithOptions:NSPointerFunctionsObjectPointerPersonality];
    UIViewController *root=nil;
    while(queue.count && seen.count<120){
        UIViewController *vc=queue.lastObject;[queue removeLastObject];
        if([seen containsObject:vc])continue;
        [seen addObject:vc];
        if(vc.viewIfLoaded.window==window &&
           [@[@"YTAppReelWatchRootViewController",@"YTReelWatchRootViewController"] containsObject:MirrorMenuClass(vc)]){
            if(root && root!=vc)return nil;
            root=vc;
        }
        [queue addObjectsFromArray:vc.childViewControllers];
        if(vc.presentedViewController)[queue addObject:vc.presentedViewController];
    }
    return root;
}
static BOOL MirrorMenuShortPlayerMatches(UIView *player,UIViewController *root,NSString *active,UIWindow *window){
    if(!player || player.window!=window || !active.length)return NO;
    UIViewController *controller=ControllerForPlayer(player);
    if(!controller || PlaybackShortsRoot(player,controller)!=root)return NO;
    // Require actual active identity, not just the root's fallback video ID.
    return [CurrentVideo(controller) isEqualToString:active] && [SessionVideo(controller,root) isEqualToString:active];
}
static UIView *MirrorMenuPlayer(UIView *source,NSUInteger mode,UIViewController *root){
    if(!source.window)return nil;
    UIView *direct=FindPlayer(source);
    if(mode==1){
        if(direct && direct.window==source.window && ControllerForPlayer(direct) && !PlaybackShortsRoot(direct,ControllerForPlayer(direct)))return direct;
        return nil; // deliberately no global-player fallback
    }
    NSString *active=VideoID(Get(root,@"activeReelPlaybackVideoID"));
    if(!root || root.viewIfLoaded.window!=source.window || !active.length)return nil;
    if(MirrorMenuShortPlayerMatches(direct,root,active,source.window))return direct;
    UIView *container=ShortsAncestor(source);
    UIButton *oldButton=objc_getAssociatedObject(container,&ButtonKey);
    YTMirrorBinding *oldBinding=objc_getAssociatedObject(oldButton,&BindingKey);
    if(MirrorMenuShortPlayerMatches(oldBinding.player,root,active,source.window))return oldBinding.player;
    // Bound the scan to this visible reel root; reject ambiguous matching players.
    UIView *base=root.viewIfLoaded;if(!base)return nil;
    NSMutableArray<UIView *> *queue=[NSMutableArray arrayWithObject:base];UIView *match=nil;NSUInteger visited=0;
    while(queue.count && visited++<900){
        UIView *v=queue.lastObject;[queue removeLastObject];
        if(v.hidden || v.alpha<0.01 || v.window!=source.window)continue;
        if([v isKindOfClass:PlayerClass]){
            if(MirrorMenuShortPlayerMatches(v,root,active,source.window)){
                if(match && match!=v)return nil;
                match=v;
            }
            continue;
        }
        for(UIView *child in v.subviews)if(queue.count<900)[queue addObject:child];
    }
    return queue.count?nil:match;
}
// Read the existing button binding so both the old control and the new menu reflect real state.
static UIButton *MirrorMenuOldButton(UIView *player){
    YTMirrorBinding *binding=objc_getAssociatedObject(player,&BindingKey);
    return binding.button;
}
static BOOL MirrorMenuApply(UIView *player,YTMirrorSession *captured,NSString *expectedVideoID,NSUInteger operation,BOOL value){
    if(!player.window || !expectedVideoID.length || !NSThread.isMainThread)return NO;
    UIViewController *controller=ControllerForPlayer(player);
    if(!controller)return NO;
    YTMirrorSession *state=ResolveSession(player,controller);
    if(state!=captured || state.live || ![state.videoID isEqualToString:expectedVideoID])return NO;
    UIViewController *root=PlaybackShortsRoot(player,controller);
    if(root && ![CurrentVideo(controller) isEqualToString:VideoID(Get(root,@"activeReelPlaybackVideoID"))])return NO;
    UIButton *button=MirrorMenuOldButton(player);
    if(operation==0){
        if(state.enabled==value)return YES;
        NSArray<CALayer *> *renderers=value?VideoRenderers(player):nil;
        if(value && !renderers.count){MirrorMenuLogEvent(@"Mirror rejected: no video renderers");return NO;}
        state.enabled=value;RefreshPlayer(player,button,renderers);
    }else{
        if(IsVideoRemembered(state.videoID)==value)return YES;
        if(value){
            NSDictionary *fields=MirrorInfoAtSave(controller,player,state.videoID);
            MirrorRemember(state.videoID,fields);
        }else MirrorForget(@[state.videoID]);
        // Same behavior as the existing player's long press, not the library's delete action.
        state.enabled=value;
        RefreshPlayer(player,button,nil);
    }
    MirrorSyncMemoryBadges();
    return YES;
}
// Work only with the native button's existing titleLabel and imageView. No visual copies.
@interface YTMirrorMenuRelay : NSObject
@property(nonatomic,weak) UIButton *row;
@property(nonatomic,weak) UISwitch *control;
@property(nonatomic,weak) UIView *player;
@property(nonatomic,weak) YTMirrorSession *session;
@property(nonatomic,copy) NSString *videoID;
@property(nonatomic) NSUInteger operation;
@property(nonatomic) NSUInteger mode;
@property(nonatomic) BOOL direct;
@property(nonatomic) BOOL handled;
@property(nonatomic) BOOL desired;
@property(nonatomic) BOOL reported;
@property(nonatomic) BOOL fontAdjusted;
- (void)changed;
- (void)rowControlTapped;
- (void)rowTapped;
- (void)performOnce:(NSString *)stage;
- (void)layoutNativeContent;
@end
@implementation YTMirrorMenuRelay
- (void)layoutNativeContent{
    UIButton *row=self.row;
    if(!row)return;
    UILabel *label=row.titleLabel;
    UIImageView *image=row.imageView;
    CGFloat width=CGRectGetWidth(row.bounds),height=CGRectGetHeight(row.bounds);
    if(width<=0 || height<=0)return;
    // Set the font once when the native row is actually presented; do not fight
    // a host that later regenerates the native label or schedules its own layout.
    if(!self.fontAdjusted && row.window && label.superview && [label isDescendantOfView:row]){
        self.fontAdjusted=YES;
        UIFont *font=[UIFont systemFontOfSize:self.mode==1?17:16 weight:self.mode==1?UIFontWeightSemibold:UIFontWeightRegular];
        if(![label.font isEqual:font])label.font=font;
        NSAttributedString *attributed=label.attributedText;
        if(attributed.length){
            UIFont *existing=[attributed attribute:NSFontAttributeName atIndex:0 effectiveRange:NULL];
            if(existing && ![existing isEqual:font]){
                NSMutableAttributedString *updated=[attributed mutableCopy];
                [updated addAttribute:NSFontAttributeName value:font range:NSMakeRange(0,updated.length)];
                label.attributedText=updated;
            }
        }
    }
    CGFloat left=16,icon=24,gap=self.mode==1?12:20;
    CGFloat switchWidth=self.control.intrinsicContentSize.width;
    if(switchWidth<=0)switchWidth=52;
    CGFloat right=MAX(left+icon+gap,width-16-switchWidth-12);
    if(image.superview && [image isDescendantOfView:row]){
        image.contentMode=UIViewContentModeScaleAspectFit;
        CGRect frame=[row convertRect:CGRectMake(left,(height-icon)/2,icon,icon) toView:image.superview];
        if(!CGRectEqualToRect(image.frame,frame))image.frame=frame;
    }
    if(label.superview && [label isDescendantOfView:row]){
        label.textAlignment=NSTextAlignmentLeft;
        label.lineBreakMode=NSLineBreakByTruncatingTail;
        CGRect frame=[row convertRect:CGRectMake(left+icon+gap,0,MAX(0,right-left-icon-gap),height) toView:label.superview];
        if(!CGRectEqualToRect(label.frame,frame))label.frame=frame;
    }
    if(!self.reported && row.window && CGRectGetWidth(self.control.bounds)>0){
        self.reported=YES;
        MirrorMenuLogEvent([NSString stringWithFormat:@"LAYOUT native mode=%lu operation=%lu row=%@ class=%@ title=%@ font=%@/%.1f hidden=%d image=%@ hidden=%d switch=%@",
            (unsigned long)self.mode,(unsigned long)self.operation,NSStringFromCGRect(row.bounds),MirrorMenuClass(row),
            NSStringFromCGRect(label.frame),label.font.fontName,label.font.pointSize,label.hidden,
            NSStringFromCGRect(image.frame),image.hidden,NSStringFromCGRect(self.control.frame)]);
    }
}
- (void)changed{
    if(self.handled || !self.control)return;
    self.desired=self.control.on;self.direct=YES;
    UIButton *row=self.row;
    // Verify there is still a native target, excluding our fallback touch-up observer.
    BOOL nativeTarget=NO;
    for(id target in row.allTargets){
        if(target!=self){nativeTarget=YES;break;}
    }
    if(!row.window || !nativeTarget){
        self.direct=NO;
        [self.control setOn:(self.operation==0?self.session.enabled:IsVideoRemembered(self.session.videoID)) animated:YES];
        MirrorMenuLogEvent(@"SKIP direct switch without native row action");
        return;
    }
    [self performOnce:@"switch"];
    MirrorMenuLogEvent(@"DISPATCH native dismissal from switch");
    [row sendActionsForControlEvents:UIControlEventTouchUpInside];
}
- (void)rowControlTapped{
    [self performOnce:@"row-touch-up"];
}
- (void)rowTapped{
    MirrorMenuLogEvent([NSString stringWithFormat:@"CALLBACK handled=%d operation=%lu",self.handled,(unsigned long)self.operation]);
    [self performOnce:@"native-callback"];
}
- (void)performOnce:(NSString *)stage{
    if(self.handled || !NSThread.isMainThread)return;
    self.handled=YES;
    YTMirrorSession *session=self.session;
    BOOL current=self.operation==0?session.enabled:IsVideoRemembered(session.videoID);
    BOOL next=self.direct?self.desired:!current;
    MirrorMenuLogEvent([NSString stringWithFormat:@"BEGIN stage=%@ operation=%lu requested=%d",stage,(unsigned long)self.operation,next]);
    BOOL valid=session && [session.videoID isEqualToString:self.videoID];
    BOOL success=valid && MirrorMenuApply(self.player,session,self.videoID,self.operation,next);
    BOOL actual=self.operation==0?session.enabled:IsVideoRemembered(session.videoID);
    [self.control setOn:actual animated:YES];
    MirrorMenuLogEvent([NSString stringWithFormat:@"ACTION stage=%@ operation=%@ direct=%d requested=%d success=%d actual=%d",
        stage,self.operation==0?@"mirror":@"memory",self.direct,next,success,actual]);
}
@end

// Post-layout adjustments only for our two associated rows. All other rows run original layout only.
static void MirrorMenuInstallRowLayout(Class cls){
    static NSMutableSet<NSString *> *installed;
    if(!cls || cls==UIButton.class)return;
    if(!installed)installed=[NSMutableSet set];
    NSString *name=NSStringFromClass(cls);
    if([installed containsObject:name])return;
    SEL layout=@selector(layoutSubviews);
    Method method=class_getInstanceMethod(cls,layout);
    if(!MirrorMenuABI(method,'v',""))return;
    IMP original=method_getImplementation(method);
    IMP hook=imp_implementationWithBlock(^(UIButton *row){
        ((void(*)(id,SEL))original)(row,layout);
        YTMirrorMenuRelay *relay=objc_getAssociatedObject(row,&MirrorMenuRelayKey);
        if(relay && NSThread.isMainThread)[relay layoutNativeContent];
    });
    InstallHook(cls,layout,method,hook);
    [installed addObject:name];
    MirrorMenuLogEvent([NSString stringWithFormat:@"Native row layout hook installed class=%@",name]);
}
static BOOL MirrorMenuChinese(void){
    NSString *language=NSBundle.mainBundle.preferredLocalizations.firstObject?:NSLocale.preferredLanguages.firstObject;
    return [language.lowercaseString hasPrefix:@"zh"];
}
static id MirrorMenuMake(UIView *player,YTMirrorSession *session,NSUInteger mode,NSUInteger operation){
    Class cls=NSClassFromString(@"YTActionSheetAction");
    SEL make=NSSelectorFromString(@"actionWithTitle:currentValue:iconImage:accessibilityIdentifier:handler:");
    SEL dismiss=NSSelectorFromString(@"setShouldDismissOnAction:");
    if(!MirrorMenuABI(class_getClassMethod(cls,make),'@',"@@@@@") ||
       !MirrorMenuABI(class_getInstanceMethod(cls,dismiss),'v',"B"))return nil;
    BOOL chinese=MirrorMenuChinese();
    NSString *title=operation==0?(chinese?@"\u955c\u50cf":@"Mirror"):(chinese?@"\u4fdd\u5b58\u955c\u50cf\u8bb0\u5fc6":@"Save Mirror Memory");
    NSString *identifier=operation==0?@"YTMirror.Menu.Mirror":@"YTMirror.Menu.Memory";
    UIImageSymbolConfiguration *config=[UIImageSymbolConfiguration configurationWithPointSize:22 weight:UIImageSymbolWeightMedium];
    UIImage *icon=[[UIImage systemImageNamed:operation==0?@"arrow.left.and.right.square":@"brain.head.profile" withConfiguration:config] imageWithRenderingMode:UIImageRenderingModeAlwaysTemplate];
    if(!icon)return nil;
    UISwitch *control=[[UISwitch alloc]initWithFrame:CGRectZero];
    [control setOn:operation==0?session.enabled:IsVideoRemembered(session.videoID) animated:NO];
    YTMirrorMenuRelay *relay=[YTMirrorMenuRelay new];relay.operation=operation;relay.mode=mode;relay.player=player;relay.session=session;relay.videoID=session.videoID;relay.control=control;
    void (^handler)(id)=[^(__unused id action){[relay rowTapped];} copy];
    id action=((id(*)(id,SEL,id,id,id,id,id))objc_msgSend)(cls,make,title,@"",icon,identifier,handler);
    id rawRow=MirrorMenuRead(action,"_button");
    if(![action isKindOfClass:cls] || ![rawRow isKindOfClass:UIButton.class])return nil;
    UIButton *row=rawRow;relay.row=row;
    row.accessibilityIdentifier=identifier;row.accessibilityLabel=title;
    control.accessibilityLabel=title;
    control.translatesAutoresizingMaskIntoConstraints=NO;[row addSubview:control];
    [NSLayoutConstraint activateConstraints:@[[control.centerYAnchor constraintEqualToAnchor:row.centerYAnchor],
        [control.trailingAnchor constraintEqualToAnchor:row.trailingAnchor constant:-16]]];
    [control addTarget:relay action:@selector(changed) forControlEvents:UIControlEventValueChanged];
    objc_setAssociatedObject(action,&MirrorMenuActionKey,@YES,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    objc_setAssociatedObject(row,&MirrorMenuRelayKey,relay,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    ((void(*)(id,SEL,BOOL))objc_msgSend)(action,dismiss,YES);
    MirrorMenuInstallRowLayout([row class]);
    [row addTarget:relay action:@selector(rowControlTapped) forControlEvents:UIControlEventTouchUpInside];
    [row setNeedsLayout];
    return action;
}
static id MirrorMenuAppend(id source,id responder,id original){
    if(!NSThread.isMainThread || ![original isKindOfClass:NSArray.class])return original;
    NSString *name=MirrorMenuClass(responder);
    BOOL normal=[name isEqualToString:@"YTMainAppVideoPlayerOverlayViewController"];
    BOOL shorts=[name isEqualToString:@"YTELMView"];
    if(!normal && !shorts)return original;
    UIView *gear=nil;
    if(normal){
        gear=MirrorMenuGear;
        if(!gear || CFAbsoluteTimeGetCurrent()>MirrorMenuGearUntil)return original;
        MirrorMenuGear=nil;MirrorMenuGearUntil=0;
    }
    NSArray *actions=original;
    if(!actions.count || actions.count>32)return original;
    UIView *view=[source isKindOfClass:UIView.class]?source:nil;
    if(!view.window)return original;
    NSUInteger elements=0,ordinary=0,markers=0;
    for(id action in actions){
        if(objc_getAssociatedObject(action,&MirrorMenuActionKey) || ![MirrorMenuClass(action) isEqualToString:@"YTActionSheetAction"])return original;
        id button=MirrorMenuRead(action,"_button");NSString *cls=MirrorMenuClass(button);
        if([cls isEqualToString:@"YTMenuItemElementsMDCButton"])elements++;
        if([cls isEqualToString:@"YTMenuItemMDCButton"])ordinary++;
        if(shorts && [button isKindOfClass:UIView.class] &&
           [@[@"\u8bf4\u660e",@"\u6e05\u5c4f",@"Description",@"Clear display"] containsObject:MirrorMenuLabel(button)])markers++;
    }
    NSUInteger mode=0;UIViewController *root=nil;
    if(normal && view==gear && MirrorMenuAncestor(gear,@"YTMainAppControlsOverlayView") && elements==actions.count && elements>=3)mode=1;
    if(shorts && markers>=2 && ordinary>=2 && [@[@"_ASDisplayView",@"YTELMView"] containsObject:MirrorMenuClass(view)]){
        root=MirrorMenuVisibleReel(view.window,view);if(root)mode=2;
    }
    if(!mode)return original;
    UIView *player=MirrorMenuPlayer(view,mode,root);
    if(!player){MirrorMenuLogEvent([NSString stringWithFormat:@"SKIP mode=%lu player unresolved",(unsigned long)mode]);return original;}
    YTMirrorSession *session=ResolveSession(player,ControllerForPlayer(player));
    if(!session.videoID.length || session.live){MirrorMenuLogEvent(@"SKIP absent or live session");return original;}
    id mirror=MirrorMenuMake(player,session,mode,0),memory=MirrorMenuMake(player,session,mode,1);
    if(!mirror || !memory){MirrorMenuLogEvent(@"SKIP menu factory or row creation failed");return original;}
    NSMutableArray *result=[NSMutableArray arrayWithObjects:mirror,memory,nil];[result addObjectsFromArray:actions];
    MirrorMenuLogEvent([NSString stringWithFormat:@"PREPEND mode=%lu rows=%lu mirror=%d memory=%d",(unsigned long)mode,(unsigned long)result.count,session.enabled,IsVideoRemembered(session.videoID)]);
    return result;
}
static void MirrorMenuInstall(void){
    static BOOL installed;if(installed)return;installed=YES;
    // The previously observed native dialog tap is the earliest validated row callback.
    Class dialog=NSClassFromString(@"YTMinimumWidthDialogView");
    SEL tap=NSSelectorFromString(@"actionButtonDidTap:");
    Method tapMethod=class_getInstanceMethod(dialog,tap);
    if(MirrorMenuABI(tapMethod,'v',"@")){
        IMP originalTap=method_getImplementation(tapMethod);
        IMP earlyTap=imp_implementationWithBlock(^(id self,id button){
            YTMirrorMenuRelay *relay=objc_getAssociatedObject(button,&MirrorMenuRelayKey);
            if(relay && NSThread.isMainThread){
                MirrorMenuLogEvent([NSString stringWithFormat:@"DIALOG enter operation=%lu handled=%d",(unsigned long)relay.operation,relay.handled]);
                [relay performOnce:@"dialog-before-original"];
            }
            ((void(*)(id,SEL,id))originalTap)(self,tap,button);
            if(relay)MirrorMenuLogEvent(@"DIALOG return");
        });
        InstallHook(dialog,tap,tapMethod,earlyTap);
        MirrorMenuLogEvent(@"Dialog early tap hook installed");
    }
    Class overlay=NSClassFromString(@"YTMainAppControlsOverlayView");
    SEL gear=NSSelectorFromString(@"didPressOverflow:");Method g=class_getInstanceMethod(overlay,gear);
    if(MirrorMenuABI(g,'v',"@")){
        IMP original=method_getImplementation(g);
        IMP hook=imp_implementationWithBlock(^(id self,id sender){
            if(NSThread.isMainThread && [sender isKindOfClass:UIView.class] && [MirrorMenuClass(sender) isEqualToString:@"YTQTMButton"]){
                MirrorMenuGear=sender;MirrorMenuGearUntil=CFAbsoluteTimeGetCurrent()+2;
            }
            ((void(*)(id,SEL,id))original)(self,gear,sender);
        });
        InstallHook(overlay,gear,g,hook);
    }
    Class menu=NSClassFromString(@"YTMenuController");
    SEL array=NSSelectorFromString(@"actionsForRenderers:fromView:entry:shouldLogItems:firstResponder:");
    Method m=class_getInstanceMethod(menu,array);
    if(MirrorMenuABI(m,'@',"@@@B@")){
        IMP original=method_getImplementation(m);
        IMP hook=imp_implementationWithBlock(^id(id self,id renderers,id view,id entry,BOOL logItems,id responder){
            id result=((id(*)(id,SEL,id,id,id,BOOL,id))original)(self,array,renderers,view,entry,logItems,responder);
            @try{return MirrorMenuAppend(view,responder,result);}
            @catch(__unused NSException *error){MirrorMenuLogEvent(@"SKIP menu append exception");return result;}
        });
        InstallHook(menu,array,m,hook);
        MirrorMenuLogEvent(@"Menu action hook installed");
    }
}
// Only development diagnostics: no view probing. Export via existing search-box gesture.
@interface YTMirrorMenuLogExporter : NSObject
- (void)share:(UITapGestureRecognizer *)gesture;
@end
@implementation YTMirrorMenuLogExporter
- (void)share:(UITapGestureRecognizer *)gesture{
    if(gesture.state!=UIGestureRecognizerStateRecognized)return;
    UIViewController *owner=gesture.view.window.rootViewController;
    while(owner.presentedViewController && !owner.presentedViewController.isBeingDismissed)owner=owner.presentedViewController;
    if(!owner || owner.isBeingDismissed)return;
    NSURL *url=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"YTMirror-Menu-Dev-%@.txt",NSUUID.UUID.UUIDString]]];
    if(![(MirrorMenuLog?:@"No menu events captured") writeToURL:url atomically:YES encoding:NSUTF8StringEncoding error:nil])return;
    UIActivityViewController *share=[[UIActivityViewController alloc]initWithActivityItems:@[url] applicationActivities:nil];
    share.popoverPresentationController.sourceView=gesture.view;share.popoverPresentationController.sourceRect=gesture.view.bounds;
    [owner presentViewController:share animated:YES completion:nil];
}
@end
static void MirrorMenuAttachExport(UIView *box){
    if(!box || objc_getAssociatedObject(box,&MirrorMenuExportKey))return;
    static YTMirrorMenuLogExporter *exporter;if(!exporter)exporter=[YTMirrorMenuLogExporter new];
    UITapGestureRecognizer *gesture=[[UITapGestureRecognizer alloc]initWithTarget:exporter action:@selector(share:)];
    gesture.numberOfTouchesRequired=2;gesture.numberOfTapsRequired=2;gesture.cancelsTouchesInView=YES;
    [box addGestureRecognizer:gesture];objc_setAssociatedObject(box,&MirrorMenuExportKey,gesture,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
