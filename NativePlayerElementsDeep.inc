// Development-only diagnostics. No payload bytes, commands, or private model mutation.
static NSMutableSet<NSString *> *MirrorMenuDeepClasses, *MirrorMenuDeepProtocols, *MirrorMenuDeepHooks, *MirrorMenuDeepStores;
static NSMapTable *MirrorMenuDeepComponents;
static NSUInteger MirrorMenuDeepStateDepth, MirrorMenuDeepTapDepth, MirrorMenuDeepEvents[3], MirrorMenuDeepLinks;
static NSString *MirrorMenuDeepStateKey;
static BOOL MirrorMenuDeepEvent(unsigned route) {
    if(!MirrorMenuUpstreamActive() || MirrorMenuDeepEvents[route]>=80)return NO;
    MirrorMenuDeepEvents[route]++;return YES;
}
static void MirrorMenuDeepProtocol(Protocol *p,NSUInteger depth) {
    if(!p || depth>2 || MirrorMenuDeepProtocols.count>=30)return;
    NSString *name=NSStringFromProtocol(p);
    if([MirrorMenuDeepProtocols containsObject:name])return;
    [MirrorMenuDeepProtocols addObject:name];
    MirrorMenuProbeAppend([@"DEEP PROTOCOL " stringByAppendingString:name]);
    for(int required=0;required<2;required++)for(int instance=0;instance<2;instance++){
        unsigned count=0;
        struct objc_method_description *list=protocol_copyMethodDescriptionList(p,required,instance,&count);
        for(unsigned i=0;i<count && i<100;i++)
            MirrorMenuProbeAppend([NSString stringWithFormat:@"  PROTO %@ %c %s %s",required?@"required":@"optional",instance?'-':'+',sel_getName(list[i].name),list[i].types?:"?"]);
        if(count>100)MirrorMenuProbeAppend(@"  PROTO inventory capped");
        free(list);
    }
    unsigned n=0;Protocol *__unsafe_unretained *parents=protocol_copyProtocolList(p,&n);
    for(unsigned i=0;i<n && i<12;i++)MirrorMenuDeepProtocol(parents[i],depth+1);
    free(parents);
}
static void MirrorMenuDeepInventory(Class cls) {
    if(!cls || MirrorMenuDeepClasses.count>=24)return;
    NSString *name=NSStringFromClass(cls);
    if([MirrorMenuDeepClasses containsObject:name])return;
    [MirrorMenuDeepClasses addObject:name];
    MirrorMenuProbeAppend([NSString stringWithFormat:@"DEEP CLASS %@ : %@",name,NSStringFromClass(class_getSuperclass(cls))]);
    for(int kind=0;kind<2;kind++){
        unsigned count=0;Method *list=class_copyMethodList(kind?object_getClass(cls):cls,&count);
        MirrorMenuProbeAppend([NSString stringWithFormat:@"  DEEP %@ method count=%u",kind?@"class":@"instance",count]);
        for(unsigned i=0;i<count && i<220;i++)MirrorMenuProbeAppend([NSString stringWithFormat:@"  %c %s %s",kind?'+':'-',sel_getName(method_getName(list[i])),method_getTypeEncoding(list[i])?:"?"]);
        if(count>220)MirrorMenuProbeAppend(@"  DEEP method inventory capped");
        free(list);
    }
    unsigned n=0;objc_property_t *properties=class_copyPropertyList(cls,&n);
    for(unsigned i=0;i<n && i<120;i++)MirrorMenuProbeAppend([NSString stringWithFormat:@"  PROPERTY %s %s",property_getName(properties[i]),property_getAttributes(properties[i])?:"?"]);
    free(properties);
    Ivar *ivars=class_copyIvarList(cls,&n);
    for(unsigned i=0;i<n && i<120;i++)MirrorMenuProbeAppend([NSString stringWithFormat:@"  IVAR %s %s",ivar_getName(ivars[i]),ivar_getTypeEncoding(ivars[i])?:"?"]);
    free(ivars);
    Protocol *__unsafe_unretained *protocols=class_copyProtocolList(cls,&n);
    for(unsigned i=0;i<n && i<12;i++)MirrorMenuDeepProtocol(protocols[i],0);
    free(protocols);
}
static NSString *MirrorMenuDeepValue(id value) {
    return [NSString stringWithFormat:@"%@ alias=%@ bytes=%lu",MirrorMenuProbeClass(value),MirrorMenuUpstreamAlias(value),
        (unsigned long)([value isKindOfClass:NSData.class]?[value length]:0)];
}
static BOOL MirrorMenuDeepExactObjects(Method m,const char *result,unsigned count) {
    if(!m || method_getNumberOfArguments(m)!=count+2)return NO;
    char *r=method_copyReturnType(m);BOOL ok=r && !strcmp(r,result);free(r);
    for(unsigned i=0;ok && i<count;i++){char *a=method_copyArgumentType(m,i+2);ok=a && !strcmp(a,"@");free(a);}
    return ok;
}
static BOOL MirrorMenuDeepOwn(Class cls,SEL sel) {
    unsigned n=0;Method *list=class_copyMethodList(cls,&n);BOOL found=NO;
    for(unsigned i=0;i<n;i++)if(method_getName(list[i])==sel){found=YES;break;}
    free(list);return found;
}
static BOOL MirrorMenuDeepOnce(Class cls,SEL sel) {
    NSString *k=[NSString stringWithFormat:@"%@/%@",NSStringFromClass(cls),NSStringFromSelector(sel)];
    if([MirrorMenuDeepHooks containsObject:k])return NO;
    [MirrorMenuDeepHooks addObject:k];return YES;
}
static void MirrorMenuDeepStoreEvent(id self,NSString *name,id a,id b,id c) {
    if(!MirrorMenuUpstreamActive() || !MirrorMenuDeepStateDepth || !MirrorMenuDeepEvent(0))return;
    @try{MirrorMenuProbeAppend([NSString stringWithFormat:@"DEEP STORE CALL %@ %@ state=%@ | A %@ | B %@ | C %@",
        MirrorMenuProbeClass(self),name,MirrorMenuDeepStateKey,MirrorMenuDeepValue(a),MirrorMenuDeepValue(b),MirrorMenuDeepValue(c)]);}
    @catch(__unused NSException *error){}
}
static void MirrorMenuDeepStoreHooks(Class cls) {
    if(!cls)return;
    unsigned n=0;Method *list=class_copyMethodList(cls,&n);
    NSUInteger installed=0;
    for(unsigned i=0;i<n && installed<12;i++){
        Method m=list[i];SEL sel=method_getName(m);NSString *name=NSStringFromSelector(sel),*lower=name.lowercaseString;
        if(!([lower hasPrefix:@"set"] || [lower hasPrefix:@"write"] || [lower hasPrefix:@"update"] || [lower hasPrefix:@"put"] || [lower hasPrefix:@"remove"]))continue;
        if(![lower containsString:@"key"] || !([lower containsString:@"byte"] || [lower containsString:@"data"]))continue;
        unsigned count=method_getNumberOfArguments(m)-2;
        if(count<1 || count>3 || !MirrorMenuDeepExactObjects(m,"v",count) || !MirrorMenuDeepOnce(cls,sel))continue;
        IMP original=method_getImplementation(m),hook=NULL;
        if(count==1)hook=imp_implementationWithBlock(^(id self,id a){MirrorMenuDeepStoreEvent(self,name,a,nil,nil);((void(*)(id,SEL,id))original)(self,sel,a);});
        if(count==2)hook=imp_implementationWithBlock(^(id self,id a,id b){MirrorMenuDeepStoreEvent(self,name,a,b,nil);((void(*)(id,SEL,id,id))original)(self,sel,a,b);});
        if(count==3)hook=imp_implementationWithBlock(^(id self,id a,id b,id c){MirrorMenuDeepStoreEvent(self,name,a,b,c);((void(*)(id,SEL,id,id,id))original)(self,sel,a,b,c);});
        if(hook){InstallHook(cls,sel,m,hook);installed++;MirrorMenuProbeAppend([NSString stringWithFormat:@"DEEP installed STORE %@ %@",NSStringFromClass(cls),name]);}
    }
    free(list);
}
static void MirrorMenuDeepStore(id store) {
    if(!store)return;
    Class cls=[store class];NSString *storeClass=NSStringFromClass(cls);BOOL fresh=![MirrorMenuDeepStores containsObject:storeClass];if(!fresh)return;[MirrorMenuDeepStores addObject:storeClass];
    MirrorMenuDeepInventory(cls);MirrorMenuDeepStoreHooks(cls);
    if(fresh)for(NSString *ivar in @[@"_byteStore",@"_store",@"_runtimeConfig",@"_storeDelegate",@"_observerRegistry"]){
        id child=MirrorMenuTestRead(store,ivar.UTF8String);
        if(!child)continue;
        NSString *name=MirrorMenuProbeClass(child);
        MirrorMenuProbeAppend([NSString stringWithFormat:@"DEEP STORE LINK %@ -> %@",ivar,name]);
        if([name hasPrefix:@"ELM"] || [name hasPrefix:@"YTELM"]){
            MirrorMenuDeepInventory([child class]);
            if([ivar isEqualToString:@"_byteStore"] || [ivar isEqualToString:@"_store"])MirrorMenuDeepStoreHooks([child class]);
        }
    }
}
static NSString *MirrorMenuDeepStateBegin(id key) {
    if(!MirrorMenuUpstreamActive())return nil;
    NSString *previous=MirrorMenuDeepStateKey?:@"none";
    MirrorMenuDeepStateKey=MirrorMenuUpstreamAlias(key);MirrorMenuDeepStateDepth++;
    return previous;
}
static void MirrorMenuDeepStateEnd(NSString *previous) {
    if(previous && MirrorMenuDeepStateDepth){MirrorMenuDeepStateDepth--;MirrorMenuDeepStateKey=previous;}
}
static BOOL MirrorMenuDeepTracked(id object) {
    return object && [MirrorMenuDeepComponents objectForKey:object]!=nil;
}
static void MirrorMenuDeepTrack(id object,NSString *origin) {
    if(!object || MirrorMenuDeepLinks>=48)return;
    Class component=NSClassFromString(@"ELMComponent");
    if(!component || ![object isKindOfClass:component] || MirrorMenuDeepTracked(object))return;
    @try{
        NSString *token=[NSString stringWithFormat:@"C%lu",(unsigned long)++MirrorMenuDeepLinks];
        [MirrorMenuDeepComponents setObject:token forKey:object];
        id uri=MirrorMenuTestGet(object,@"templateURI"),key=MirrorMenuTestGet(object,@"key");
        MirrorMenuProbeAppend([NSString stringWithFormat:@"DEEP COMPONENT %@ origin=%@ class=%@ template=%@ key=%@",token,origin,MirrorMenuProbeClass(object),MirrorMenuDeepValue(uri),MirrorMenuDeepValue(key)]);
        MirrorMenuDeepInventory([object class]);
    }@catch(__unused NSException *error){}
}
static void MirrorMenuDeepInstallComponent(void) {
    Class cls=NSClassFromString(@"ELMComponent");
    SEL sel=NSSelectorFromString(@"storeDidUpdateAtKey:withPreviousBytes:newBytes:");
    Method m=class_getInstanceMethod(cls,sel);
    if(cls && MirrorMenuDeepOwn(cls,sel) && MirrorMenuDeepExactObjects(m,"v",3) && MirrorMenuDeepOnce(cls,sel)){
        IMP original=method_getImplementation(m);
        IMP hook=imp_implementationWithBlock(^(id self,id key,id previous,id next){
            if(MirrorMenuUpstreamActive() && (MirrorMenuDeepStateDepth || MirrorMenuDeepTracked(self)) && MirrorMenuDeepEvent(0))@try{
                MirrorMenuProbeAppend([NSString stringWithFormat:@"DEEP STORE NOTIFY component=%@ state=%@ key=%@ previous=%@ next=%@",
                    [MirrorMenuDeepComponents objectForKey:self]?:@"unmapped",MirrorMenuDeepStateKey,MirrorMenuDeepValue(key),MirrorMenuDeepValue(previous),MirrorMenuDeepValue(next)]);
            }@catch(__unused NSException *error){}
            ((void(*)(id,SEL,id,id,id))original)(self,sel,key,previous,next);
        });
        InstallHook(cls,sel,m,hook);MirrorMenuProbeAppend(@"DEEP installed component store notification");
    }
    for(NSString *className in @[@"ELMComponent",@"ELMNodeController"]){
        Class target=NSClassFromString(className);SEL update=NSSelectorFromString(@"updateWithElement:");Method method=class_getInstanceMethod(target,update);
        if(!target || !MirrorMenuDeepOwn(target,update) || !MirrorMenuDeepExactObjects(method,"v",1) || !MirrorMenuDeepOnce(target,update))continue;
        IMP original=method_getImplementation(method);
        IMP hook=imp_implementationWithBlock(^(id self,id element){
            if(MirrorMenuUpstreamActive() && (MirrorMenuUpstreamMaterializationDepth || MirrorMenuDeepStateDepth || MirrorMenuDeepTracked(self)) && MirrorMenuDeepEvent(1))@try{
                MirrorMenuProbeAppend([NSString stringWithFormat:@"DEEP MATERIALIZE %@ component=%@ element=%@",MirrorMenuProbeClass(self),[MirrorMenuDeepComponents objectForKey:self]?:@"unmapped",MirrorMenuProbeClass(element)]);
                if(MirrorMenuUpstreamMaterializationDepth)MirrorMenuDeepTrack(self,@"factory update");
            }@catch(__unused NSException *error){}
            ((void(*)(id,SEL,id))original)(self,update,element);
        });
        InstallHook(target,update,method,hook);MirrorMenuProbeAppend([@"DEEP installed updateWithElement: " stringByAppendingString:className]);
    }
}
static BOOL MirrorMenuDeepTapMatches(id handler) {
    if(MirrorMenuDeepTapDepth)return YES;
    for(NSString *name in @[@"_component",@"_owningComponent",@"_controller",@"_nodeController"]){
        id child=MirrorMenuTestRead(handler,name.UTF8String);
        if(MirrorMenuDeepTracked(child))return YES;
        if(child && MirrorMenuDeepTracked(MirrorMenuTestRead(child,"_owningComponent")))return YES;
    }
    return NO;
}
static void MirrorMenuDeepInstallTap(void) {
    Class dialog=NSClassFromString(@"YTMinimumWidthDialogView");
    SEL tap=NSSelectorFromString(@"actionButtonDidTap:");Method m=class_getInstanceMethod(dialog,tap);
    if(dialog && MirrorMenuDeepOwn(dialog,tap) && MirrorMenuDeepExactObjects(m,"v",1) && MirrorMenuDeepOnce(dialog,tap)){
        IMP original=method_getImplementation(m);
        IMP hook=imp_implementationWithBlock(^(id self,id button){
            BOOL trace=MirrorMenuUpstreamActive() && [@[@"YTMenuItemElementsMDCButton",@"YTMenuItemMDCButton"] containsObject:MirrorMenuProbeClass(button)];
            if(trace){MirrorMenuDeepTapDepth++;if(MirrorMenuDeepEvent(2))MirrorMenuProbeAppend([NSString stringWithFormat:@"DEEP TAP dialog button=%@",MirrorMenuProbeClass(button)]);}
            @try{((void(*)(id,SEL,id))original)(self,tap,button);}
            @finally{if(trace)MirrorMenuDeepTapDepth--;}
        });
        InstallHook(dialog,tap,m,hook);MirrorMenuProbeAppend(@"DEEP installed dialog tap");
    }
    Class touch=NSClassFromString(@"ELMTouchCommandPropertiesHandler");
    SEL handle=NSSelectorFromString(@"handleTap");Method hm=class_getInstanceMethod(touch,handle);
    if(touch && MirrorMenuDeepOwn(touch,handle) && MirrorMenuDeepExactObjects(hm,"v",0) && MirrorMenuDeepOnce(touch,handle)){
        IMP original=method_getImplementation(hm);
        IMP hook=imp_implementationWithBlock(^(id self){
            BOOL trace=NO;
            if(MirrorMenuUpstreamActive())@try{trace=MirrorMenuDeepTapMatches(self);}@catch(__unused NSException *error){}
            if(trace){MirrorMenuDeepTapDepth++;if(MirrorMenuDeepEvent(2))MirrorMenuProbeAppend(@"DEEP TAP Elements handleTap");}
            @try{((void(*)(id,SEL))original)(self,handle);}
            @finally{if(trace)MirrorMenuDeepTapDepth--;}
        });
        InstallHook(touch,handle,hm,hook);MirrorMenuProbeAppend(@"DEEP installed Elements handleTap");
    }
    Class resolver=NSClassFromString(@"ELMCommandResolverProxy");
    SEL resolve=NSSelectorFromString(@"resolve:");Method rm=class_getInstanceMethod(resolver,resolve);
    if(resolver && MirrorMenuDeepOwn(resolver,resolve) && MirrorMenuDeepExactObjects(rm,"@",1) && MirrorMenuDeepOnce(resolver,resolve)){
        IMP original=method_getImplementation(rm);
        IMP hook=imp_implementationWithBlock(^id(id self,id data){
            id result=((id(*)(id,SEL,id))original)(self,resolve,data);
            if(MirrorMenuUpstreamActive() && MirrorMenuDeepTapDepth && MirrorMenuDeepEvent(2))@try{
                MirrorMenuProbeAppend([NSString stringWithFormat:@"DEEP COMMAND resolve input=%@ result=%@",MirrorMenuDeepValue(data),MirrorMenuProbeClass(result)]);
            }@catch(__unused NSException *error){}
            return result;
        });
        InstallHook(resolver,resolve,rm,hook);MirrorMenuProbeAppend(@"DEEP installed scoped command resolver");
    }
}
static BOOL MirrorMenuDeepTouchBegin(UIWindow *window,UIEvent *event) {
    if(!MirrorMenuUpstreamActive() || window!=MirrorMenuProbeArmedWindow || event.type!=UIEventTypeTouches || event.allTouches.count!=1)return NO;
    UITouch *touch=event.allTouches.anyObject;
    if(touch.phase!=UITouchPhaseEnded)return NO;
    @try{
        for(UIView *v=touch.view;v;v=v.superview){
            if(![@[@"YTMenuItemElementsMDCButton",@"YTMenuItemMDCButton"] containsObject:MirrorMenuProbeClass(v)])continue;
            if(MirrorMenuDeepEvent(2))MirrorMenuProbeAppend([NSString stringWithFormat:@"DEEP TAP window dispatch row=%@",MirrorMenuProbeClass(v)]);
            MirrorMenuDeepTapDepth++;return YES;
        }
    }@catch(__unused NSException *error){}
    return NO;
}
static void MirrorMenuDeepTouchEnd(BOOL entered) {
    if(entered && MirrorMenuDeepTapDepth)MirrorMenuDeepTapDepth--;
}
static void MirrorMenuDeepInstallFactory(void) {
    Class cls=NSClassFromString(@"ELMNodeFactory");
    SEL sel=NSSelectorFromString(@"nodeWithElement:materializationContext:");
    Method m=class_getInstanceMethod(cls,sel);
    if(!cls || !MirrorMenuDeepOwn(cls,sel) || !m || method_getNumberOfArguments(m)!=4)return;
    char *r=method_copyReturnType(m),*a=method_copyArgumentType(m,2),*b=method_copyArgumentType(m,3);
    BOOL valid=r && a && b && !strcmp(r,"@") && !strcmp(a,"@") && (!strcmp(b,"^v") || !strcmp(b,"r^v"));
    free(r);free(a);free(b);
    if(!valid){MirrorMenuProbeAppend(@"DEEP node factory exact pointer ABI not confirmed; metadata only");return;}
    if(!MirrorMenuDeepOnce(cls,sel))return;
    IMP original=method_getImplementation(m);
    IMP hook=imp_implementationWithBlock(^id(id self,id element,const void *context){
        id result=((id(*)(id,SEL,id,const void *))original)(self,sel,element,context);
        if(MirrorMenuUpstreamActive() && MirrorMenuUpstreamMaterializationDepth && MirrorMenuDeepEvent(1))@try{
            MirrorMenuProbeAppend([NSString stringWithFormat:@"DEEP NODE FACTORY element=%@ result=%@ contextPresent=%d",MirrorMenuProbeClass(element),MirrorMenuProbeClass(result),context!=NULL]);
        }@catch(__unused NSException *error){}
        return result;
    });
    InstallHook(cls,sel,m,hook);MirrorMenuProbeAppend(@"DEEP installed factory-scoped node generation");
}
static void MirrorMenuDeepArm(void) {
    memset(MirrorMenuDeepEvents,0,sizeof(MirrorMenuDeepEvents));
    if(MirrorMenuDeepClasses)return;
    MirrorMenuDeepClasses=[NSMutableSet set];MirrorMenuDeepProtocols=[NSMutableSet set];MirrorMenuDeepHooks=[NSMutableSet set];MirrorMenuDeepStores=[NSMutableSet set];
    MirrorMenuDeepComponents=[NSMapTable mapTableWithKeyOptions:NSPointerFunctionsWeakMemory|NSPointerFunctionsObjectPointerPersonality valueOptions:NSPointerFunctionsStrongMemory];
    for(NSString *name in @[@"YTELMStoreImpl",@"ELMComponent",@"ELMNodeController",@"ELMNodeFactory",@"ELMTouchCommandPropertiesHandler",@"ELMCommandContext",@"ELMCommandResolverProxy",@"ELMPBShowActionSheetCommand",@"ELMPBUpdateActionSheetCommand",@"YTIElementRenderer",@"YTIElementRendererCompatibilityOptions"]){
        Class cls=NSClassFromString(name);
        if(cls)MirrorMenuDeepInventory(cls);else MirrorMenuProbeAppend([@"DEEP absent " stringByAppendingString:name]);
    }
    MirrorMenuDeepProtocol(objc_getProtocol("ELMStore"),0);
    MirrorMenuDeepStoreHooks(NSClassFromString(@"YTELMStoreImpl"));
    MirrorMenuDeepInstallComponent();MirrorMenuDeepInstallTap();MirrorMenuDeepInstallFactory();
}
