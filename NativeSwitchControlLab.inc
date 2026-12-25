// Development-only isolated UIControl test, opt-in from Mirror Memory search.
static BOOL MirrorLabFrameInitMatches(Class cls) {
    Method m=class_getInstanceMethod(cls,@selector(initWithFrame:));
    if(!m || method_getNumberOfArguments(m)!=3)return NO;
    char *ret=method_copyReturnType(m),*arg=method_copyArgumentType(m,2);
    BOOL ok=ret && ret[0]=='@' && arg && strcmp(arg,@encode(CGRect))==0;
    free(ret);free(arg);return ok;
}
static void MirrorLabDescribe(Class cls) {
    for(Class c=cls;c && c!=UIView.class && c!=UIControl.class;c=class_getSuperclass(c)){
        MirrorMenuProbeDescribeClass(c);
    }
}
static NSString *MirrorLabState(id control) {
    long long val;
    for(NSString *name in @[@"isOn",@"on",@"isChecked",@"checked",@"isSelected"])
        if(MirrorMenuTestScalar(control,name,&val))return [NSString stringWithFormat:@"%@=%lld",name,val];
    return @"State getter unavailable";
}
@interface YTMirrorSwitchLabRow : UIView
@property(nonatomic,strong) UIView *sample;
@property(nonatomic,strong) UIControl *switchControl;
@property(nonatomic,strong) UILabel *status;
@property(nonatomic,strong) UIButton *load;
@property(nonatomic,copy) NSString *className;
@property(nonatomic) NSUInteger events;
@property(nonatomic) BOOL formCallback;
- (instancetype)initWithClassName:(NSString *)name;
- (void)report:(NSString *)source;
@end
@implementation YTMirrorSwitchLabRow
- (instancetype)initWithClassName:(NSString *)name {
    if(!(self=[super initWithFrame:CGRectZero]))return nil;
    self.className=name;
    UIStackView *stack=[[UIStackView alloc]init];
    stack.axis=UILayoutConstraintAxisVertical;stack.spacing=8;stack.translatesAutoresizingMaskIntoConstraints=NO;
    [self addSubview:stack];
    [NSLayoutConstraint activateConstraints:@[[stack.topAnchor constraintEqualToAnchor:self.topAnchor constant:8],
        [stack.bottomAnchor constraintEqualToAnchor:self.bottomAnchor constant:-8],
        [stack.leadingAnchor constraintEqualToAnchor:self.leadingAnchor],
        [stack.trailingAnchor constraintEqualToAnchor:self.trailingAnchor]]];
    UILabel *title=[UILabel new];title.text=name;title.font=[UIFont preferredFontForTextStyle:UIFontTextStyleHeadline];title.numberOfLines=0;
    [stack addArrangedSubview:title];
    UIView *sample=[UIView new];self.sample=sample;[stack addArrangedSubview:sample];
    [sample.heightAnchor constraintEqualToConstant:54].active=YES;
    self.status=[UILabel new];self.status.numberOfLines=0;self.status.font=[UIFont preferredFontForTextStyle:UIFontTextStyleFootnote];self.status.text=@"Not loaded";
    [stack addArrangedSubview:self.status];
    UIStackView *buttons=[[UIStackView alloc]init];buttons.axis=UILayoutConstraintAxisHorizontal;
    buttons.distribution=UIStackViewDistributionFillEqually;[stack addArrangedSubview:buttons];
    for(NSString *label in @[@"Load",@"On",@"Off",@"Read"]){
        UIButton *b=[UIButton buttonWithType:UIButtonTypeSystem];[b setTitle:label forState:UIControlStateNormal];
        [b.heightAnchor constraintGreaterThanOrEqualToConstant:44].active=YES;
        [buttons addArrangedSubview:b];
        SEL sel=@selector(readState);
        if([label isEqualToString:@"Load"]){sel=@selector(loadSample);self.load=b;}
        else if([label isEqualToString:@"On"])sel=@selector(turnOn);
        else if([label isEqualToString:@"Off"])sel=@selector(turnOff);
        [b addTarget:self action:sel forControlEvents:UIControlEventTouchUpInside];
    }
    return self;
}
- (void)report:(NSString *)source {
    NSString *state=MirrorLabState(self.switchControl);
    self.status.text=[NSString stringWithFormat:@"%@ | %@ | events=%lu",source,state,(unsigned long)self.events];
    MirrorMenuProbeAppend([NSString stringWithFormat:@"LAB %@ %@ %@ events=%lu theme=%ld",
        self.className,source,state,(unsigned long)self.events,(long)self.traitCollection.userInterfaceStyle]);
}
- (void)readState{[self report:@"Read"];}
- (void)switchChanged:(__unused UIControl *)sender {self.events++;[self report:@"ValueChanged"];}
- (void)formChanged {self.events++;[self report:@"Form callback"];}
- (void)setLabOn:(BOOL)on {
    id c=self.switchControl;if(!c){[self report:@"Load first"];return;}
    @try{
        SEL animated=NSSelectorFromString(@"setOn:animated:"),plain=NSSelectorFromString(@"setOn:");
        if(MirrorMenuTestMethodMatches(class_getInstanceMethod([c class],animated),'v',"BB"))
            ((void(*)(id,SEL,BOOL,BOOL))objc_msgSend)(c,animated,on,YES);
        else if(MirrorMenuTestMethodMatches(class_getInstanceMethod([c class],plain),'v',"B"))
            ((void(*)(id,SEL,BOOL))objc_msgSend)(c,plain,on);
        else{[self report:@"No compatible setOn API"];return;}
        [self report:on?@"Programmatic on":@"Programmatic off"];
    }@catch(__unused NSException *e){[self report:@"State setter exception"];}
}
- (void)turnOn{[self setLabOn:YES];}
- (void)turnOff{[self setLabOn:NO];}
- (void)loadSample {
    if(!self.load.enabled)return;
    self.load.enabled=NO;
    @try{
        Class cls=NSClassFromString(self.className);
        if(!cls || ![cls isSubclassOfClass:UIView.class]){self.status.text=@"Class unavailable";return;}
        MirrorLabDescribe(cls);
        BOOL form=[self.className isEqualToString:@"YTFormSwitchField"];
        BOOL lottie=[self.className isEqualToString:@"LOTAnimatedSwitch"];
        // LOTAnimatedSwitch requires animation data; do not borrow or invent host assets.
        if(lottie){self.status.text=@"Animation model required; metadata only";
            MirrorMenuProbeAppend(@"LAB LOTAnimatedSwitch not instantiated: no independent animation model verified");return;}
        UIView *v=nil;
        SEL factory=NSSelectorFromString(@"switchControl");
        if([self.className isEqualToString:@"YTAutonavSwitch"] &&
           MirrorMenuTestMethodMatches(class_getClassMethod(cls,factory),'@',""))
            v=((id(*)(id,SEL))objc_msgSend)(cls,factory);
        else if(MirrorLabFrameInitMatches(cls))
            v=[[cls alloc]initWithFrame:CGRectMake(0,0,form?260:40,form?48:24)];
        if(![v isKindOfClass:UIView.class]){self.status.text=@"Initializer unavailable";return;}
        if(form){
            SEL title=NSSelectorFromString(@"setTitle:");
            if(MirrorMenuTestMethodMatches(class_getInstanceMethod(cls,title),'v',"@"))
                ((void(*)(id,SEL,id))objc_msgSend)(v,title,@"Local switch test");
            id c=MirrorMenuTestGet(v,@"switchControl");
            if([c isKindOfClass:UIControl.class])self.switchControl=c;
            SEL target=NSSelectorFromString(@"setToggleTarget:action:");
            if(MirrorMenuTestMethodMatches(class_getInstanceMethod(cls,target),'v',"@:")){
                ((void(*)(id,SEL,id,SEL))objc_msgSend)(v,target,self,@selector(formChanged));
                self.formCallback=YES;
            }
        }else if([v isKindOfClass:UIControl.class]) self.switchControl=(UIControl *)v;
        if(self.switchControl && !self.formCallback)
            [self.switchControl addTarget:self action:@selector(switchChanged:) forControlEvents:UIControlEventValueChanged];
        // Sample is an actual host view. No custom painting, tint, or animation.
        v.translatesAutoresizingMaskIntoConstraints=NO;[self.sample addSubview:v];
        CGSize size=v.intrinsicContentSize;
        CGFloat w=(size.width>0 && size.width<300)?size.width:40;
        CGFloat h=(size.height>0 && size.height<=54)?size.height:24;
        NSMutableArray *constraints=[NSMutableArray arrayWithArray:@[[v.centerYAnchor constraintEqualToAnchor:self.sample.centerYAnchor],
            [v.leadingAnchor constraintEqualToAnchor:self.sample.leadingAnchor constant:8]]];
        if(form){[constraints addObject:[v.trailingAnchor constraintEqualToAnchor:self.sample.trailingAnchor constant:-8]];
            [constraints addObject:[v.heightAnchor constraintEqualToConstant:48]];}
        else {[constraints addObject:[v.widthAnchor constraintEqualToConstant:w]];
            [constraints addObject:[v.heightAnchor constraintEqualToConstant:h]];}
        [NSLayoutConstraint activateConstraints:constraints];
        [self report:@"Loaded"];
        MirrorMenuProbeAppend([NSString stringWithFormat:@"LAB %@ sample=%@ control=%@ intrinsic=%@ callback=%@",
            self.className,MirrorMenuProbeClass(v),MirrorMenuProbeClass(self.switchControl),NSStringFromCGSize(size),self.formCallback?@"form":@"ValueChanged"]);
    }@catch(__unused NSException *e){self.status.text=@"Initialization interrupted";MirrorMenuProbeAppend([NSString stringWithFormat:@"LAB %@ exception",self.className]);}
}
@end

@interface YTMirrorSwitchLabController : UIViewController
@property(nonatomic,strong) NSArray<YTMirrorSwitchLabRow *> *rows;
@end
@implementation YTMirrorSwitchLabController
- (void)viewDidLoad{
    [super viewDidLoad];self.title=@"Switch probe";self.view.backgroundColor=UIColor.systemBackgroundColor;
    self.navigationItem.rightBarButtonItem=[[UIBarButtonItem alloc]initWithBarButtonSystemItem:UIBarButtonSystemItemDone target:self action:@selector(closeLab)];
    UIScrollView *scroll=[UIScrollView new];scroll.translatesAutoresizingMaskIntoConstraints=NO;[self.view addSubview:scroll];
    UIStackView *stack=[UIStackView new];stack.axis=UILayoutConstraintAxisVertical;stack.spacing=14;stack.translatesAutoresizingMaskIntoConstraints=NO;[scroll addSubview:stack];
    [NSLayoutConstraint activateConstraints:@[[scroll.topAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.topAnchor],
        [scroll.bottomAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.bottomAnchor],
        [scroll.leadingAnchor constraintEqualToAnchor:self.view.leadingAnchor],[scroll.trailingAnchor constraintEqualToAnchor:self.view.trailingAnchor],
        [stack.topAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.topAnchor constant:16],
        [stack.bottomAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.bottomAnchor constant:-16],
        [stack.leadingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.leadingAnchor constant:16],
        [stack.trailingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.trailingAnchor constant:-16],
        [stack.widthAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.widthAnchor constant:-32]]];
    UILabel *note=[UILabel new];note.numberOfLines=0;note.text=@"Load one sample at a time. Tap the actual switch; test On, Off and Read. No playback or memory changes.";[stack addArrangedSubview:note];
    UILabel *choose=[UILabel new];choose.numberOfLines=0;choose.text=@"Choose ONE candidate for the next player menu (regular and Shorts). None keeps the old test only.";[stack addArrangedSubview:choose];
    UISegmentedControl *pick=[[UISegmentedControl alloc]initWithItems:@[@"None",@"ABC",@"Form",@"Auto",@"Renderer"]];pick.selectedSegmentIndex=MirrorAttachProbeSelected;
    [pick addTarget:self action:@selector(pickCandidate:) forControlEvents:UIControlEventValueChanged];[stack addArrangedSubview:pick];
    NSMutableArray *rows=[NSMutableArray array];
    for(NSString *name in @[@"ABCSwitch",@"YTFormSwitchField",@"YTAutonavSwitch",@"LOTAnimatedSwitch"]){
        YTMirrorSwitchLabRow *row=[[YTMirrorSwitchLabRow alloc]initWithClassName:name];[stack addArrangedSubview:row];[rows addObject:row];
    }
    self.rows=rows;
}
- (void)pickCandidate:(UISegmentedControl *)sender{if(sender.selectedSegmentIndex>=0)MirrorAttachProbeSelect((NSUInteger)sender.selectedSegmentIndex);}
- (void)closeLab{for(YTMirrorSwitchLabRow *row in self.rows)if(row.switchControl)[row report:@"Close"];[self dismissViewControllerAnimated:YES completion:nil];}
@end
static void MirrorMenuShowSwitchLab(UIView *source){
    [source endEditing:YES];
    UIViewController *owner=source.window.rootViewController;
    while(owner.presentedViewController && !owner.presentedViewController.isBeingDismissed)owner=owner.presentedViewController;
    if(!owner || owner.isBeingDismissed || owner.isBeingPresented)return;
    MirrorMenuProbeUntil=0;MirrorMenuProbeArmedWindow=nil;
    YTMirrorSwitchLabController *lab=[YTMirrorSwitchLabController new];
    UINavigationController *nav=[[UINavigationController alloc]initWithRootViewController:lab];
    nav.modalPresentationStyle=UIModalPresentationFullScreen;
    [owner presentViewController:nav animated:YES completion:nil];
    MirrorMenuProbeAppend(@"LAB opened");
}