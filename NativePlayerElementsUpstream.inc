// Development-only trace of the actual player menu construction. No model mutation.
static NSUInteger MirrorMenuUpstreamEvents;
static BOOL MirrorMenuUpstreamStackSeen;
static BOOL MirrorMenuUpstreamActive(void) {
    return NSThread.isMainThread && MirrorMenuProbeArmedWindow &&
        CFAbsoluteTimeGetCurrent()<MirrorMenuProbeUntil && MirrorMenuUpstreamEvents<40;
}
static void MirrorMenuUpstreamStack(void) {
    if(MirrorMenuUpstreamStackSeen)return;
    MirrorMenuUpstreamStackSeen=YES;
    NSRegularExpression *pattern=[NSRegularExpression regularExpressionWithPattern:@"[-+]\\[[A-Za-z0-9_]+ [A-Za-z0-9_:]+\\]" options:0 error:nil];
    NSUInteger count=0;
    for(NSString *frame in NSThread.callStackSymbols){
        if(count>=18)break;
        NSTextCheckingResult *match=[pattern firstMatchInString:frame options:0 range:NSMakeRange(0,frame.length)];
        if(!match)continue;
        NSString *symbol=[frame substringWithRange:match.range];
        if(![symbol containsString:@"[YT"] && ![symbol containsString:@"[ELM"])continue;
        MirrorMenuProbeAppend([@"UPSTREAM STACK " stringByAppendingString:symbol]);count++;
    }
    if(!count)MirrorMenuProbeAppend(@"UPSTREAM STACK no named host frames");
}
static void MirrorMenuUpstreamRecord(NSString *owner,SEL sel,id result,NSArray *args) {
    if(!MirrorMenuUpstreamActive())return;
    MirrorMenuUpstreamEvents++;
    @try {
        NSMutableArray *names=[NSMutableArray array];
        for(id arg in args)[names addObject:MirrorMenuProbeClass(arg)];
        MirrorMenuProbeAppend([NSString stringWithFormat:@"UPSTREAM %@ %@ args=%@ result=%@ #%p",owner,NSStringFromSelector(sel),[names componentsJoinedByString:@","],MirrorMenuProbeClass(result),(__bridge void *)result]);
        if([result isKindOfClass:NSArray.class]) {
            NSUInteger n=0;for(id item in (NSArray *)result){if(n++>=12)break;MirrorMenuProbeAppend([NSString stringWithFormat:@"  UPSTREAM result member=%@",MirrorMenuProbeClass(item)]);}
        }
        // Inspect only known model classes; never invoke an unverified constructor.
        for(id model in [args arrayByAddingObject:result?:NSNull.null]){
            if([@[@"YTIMenuRenderer",@"YTIMenuItemSupportedRenderers",@"YTIElementRenderer"] containsObject:MirrorMenuProbeClass(model)]) {
                MirrorMenuTestDescribeModel(model,0);
                if([MirrorMenuProbeClass(model) isEqualToString:@"YTIMenuRenderer"]){
                    id items=MirrorMenuTestGet(model,@"itemsArray");
                    if([items isKindOfClass:NSArray.class]){
                        MirrorMenuProbeAppend([NSString stringWithFormat:@"  UPSTREAM root items=%lu",(unsigned long)[items count]]);
                        NSUInteger i=0;for(id item in (NSArray *)items){if(i++>=16)break;MirrorMenuProbeAppend([NSString stringWithFormat:@"  UPSTREAM root member=%@",MirrorMenuProbeClass(item)]);}
                    }
                }
            }
        }
    }@catch(__unused NSException *e){MirrorMenuProbeAppend(@"UPSTREAM observation interrupted");}
}
static BOOL MirrorMenuUpstreamObjectSignature(Method m,NSUInteger n) {
    if(n>3 || method_getNumberOfArguments(m)!=n+2)return NO;
    char *r=method_copyReturnType(m);BOOL ok=r && r[0]=='@' && r[1]!='?';free(r);
    for(NSUInteger i=0;ok && i<n;i++){char *a=method_copyArgumentType(m,(unsigned)i+2);ok=a && a[0]=='@' && a[1]!='?';free(a);}
    return ok;
}
static void MirrorMenuUpstreamInstallBuilder(Class cls, NSString *owner) {
    if(!cls)return;
    unsigned count=0;Method *methods=class_copyMethodList(cls,&count);
    for(unsigned i=0;i<count;i++){
        Method m=methods[i];SEL sel=method_getName(m);NSString *name=NSStringFromSelector(sel),*lower=name.lowercaseString;
        BOOL relevant=[lower containsString:@"menu"] || [lower containsString:@"renderer"];
        BOOL factory=[lower hasPrefix:@"build"] || [lower hasPrefix:@"create"] || [lower hasPrefix:@"make"] || [lower hasPrefix:@"menu"] || [lower hasPrefix:@"overflow"] || [lower hasPrefix:@"playeroverflow"];
        if(!relevant || !factory)continue;
        NSUInteger n=method_getNumberOfArguments(m)-2;
        if(!MirrorMenuUpstreamObjectSignature(m,n)){
            MirrorMenuProbeAppend([NSString stringWithFormat:@"UPSTREAM metadata only %@ %@ %s",owner,name,method_getTypeEncoding(m)]);continue;
        }
        IMP original=method_getImplementation(m),hook=NULL;
        if(n==0)hook=imp_implementationWithBlock(^id(id self){id r=((id(*)(id,SEL))original)(self,sel);if(MirrorMenuUpstreamActive())MirrorMenuUpstreamRecord(owner,sel,r,@[]);return r;});
        if(n==1)hook=imp_implementationWithBlock(^id(id self,id a){id r=((id(*)(id,SEL,id))original)(self,sel,a);if(MirrorMenuUpstreamActive())MirrorMenuUpstreamRecord(owner,sel,r,@[a?:NSNull.null]);return r;});
        if(n==2)hook=imp_implementationWithBlock(^id(id self,id a,id b){id r=((id(*)(id,SEL,id,id))original)(self,sel,a,b);if(MirrorMenuUpstreamActive())MirrorMenuUpstreamRecord(owner,sel,r,@[a?:NSNull.null,b?:NSNull.null]);return r;});
        if(n==3)hook=imp_implementationWithBlock(^id(id self,id a,id b,id c){id r=((id(*)(id,SEL,id,id,id))original)(self,sel,a,b,c);if(MirrorMenuUpstreamActive())MirrorMenuUpstreamRecord(owner,sel,r,@[a?:NSNull.null,b?:NSNull.null,c?:NSNull.null]);return r;});
        if(hook){InstallHook(cls,sel,m,hook);MirrorMenuProbeAppend([NSString stringWithFormat:@"UPSTREAM traced %@ %@",owner,name]);}
    }
    free(methods);
}
static void MirrorMenuUpstreamArm(void) {
    MirrorMenuUpstreamEvents=0;MirrorMenuUpstreamStackSeen=NO;
    static BOOL done;if(done)return;done=YES;
    for(NSString *name in @[@"YTPlayerOverflowMenuBuilder",@"YTPlayerOverflowMenuController",@"YTPlayerOverflowMenuHelper",@"YTIWatchPlayerOverflowMenuCommand",@"YTIMenuRenderer"]){
        Class cls=NSClassFromString(name);
        if(!cls){MirrorMenuProbeAppend([@"UPSTREAM absent " stringByAppendingString:name]);continue;}
        MirrorMenuProbeDescribeClass(cls);
        if([name hasPrefix:@"YTI"]){MirrorMenuTestDescribeSchema(cls);continue;}
        MirrorMenuUpstreamInstallBuilder(cls,[@"-" stringByAppendingString:name]);
        MirrorMenuUpstreamInstallBuilder(object_getClass(cls),[@"+" stringByAppendingString:name]);
    }
    Class menu=NSClassFromString(@"YTMenuController");
    SEL sel=NSSelectorFromString(@"showMenuWithMenuRenderer:fromView:entry:firstResponder:");
    Method m=class_getInstanceMethod(menu,sel);
    if(MirrorMenuTestMethodMatches(m,'v',"@@@@")){
        IMP original=method_getImplementation(m);
        IMP hook=imp_implementationWithBlock(^(id self,id renderer,id view,id entry,id responder){
            if(MirrorMenuUpstreamActive())MirrorMenuUpstreamRecord(@"YTMenuController",sel,nil,@[renderer?:NSNull.null,view?:NSNull.null,entry?:NSNull.null,responder?:NSNull.null]);
            ((void(*)(id,SEL,id,id,id,id))original)(self,sel,renderer,view,entry,responder);
        });
        InstallHook(menu,sel,m,hook);
        MirrorMenuProbeAppend(@"UPSTREAM root presentation trace installed");
    }else MirrorMenuProbeAppend(@"UPSTREAM root presentation signature unavailable");
}