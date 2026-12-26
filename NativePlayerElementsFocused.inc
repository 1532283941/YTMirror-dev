// Development-only. Observe original calls, never construct template/model data or change host state.
// Pointer arguments below are passed through without reading or retaining them.
static NSHashTable *MirrorMenuFocusStores;
static NSMutableSet<NSString *> *MirrorMenuFocusKeys;
static NSUInteger MirrorMenuFocusCounts[4];
static BOOL MirrorMenuFocusBudget(unsigned route) {
    if(!MirrorMenuUpstreamActive() || MirrorMenuFocusCounts[route]>=90)return NO;
    MirrorMenuFocusCounts[route]++;return YES;
}
static BOOL MirrorMenuFocusScope(void) {
    return MirrorMenuUpstreamActive() && (MirrorMenuUpstreamMaterializationDepth || MirrorMenuDeepStateDepth || MirrorMenuDeepTapDepth);
}
static BOOL MirrorMenuFocusKey(id key) {
    if(![key isKindOfClass:NSString.class])return NO;
    NSNumber *token=MirrorMenuUpstreamAliases[key];return token && [MirrorMenuFocusKeys containsObject:[NSString stringWithFormat:@"K%@",token]];
}
static void MirrorMenuFocusRememberKey(id key) {
    if(!MirrorMenuUpstreamActive() || !MirrorMenuDeepStateDepth || ![key isKindOfClass:NSString.class])return;
    NSString *alias=MirrorMenuUpstreamAlias(key);
    if([alias hasPrefix:@"K"] && MirrorMenuFocusKeys.count<64)[MirrorMenuFocusKeys addObject:alias];
}
static BOOL MirrorMenuFocusStoreScope(id store,id key) {
    if(!MirrorMenuUpstreamActive())return NO;
    return MirrorMenuFocusScope() || ([MirrorMenuFocusStores containsObject:store] && MirrorMenuFocusKey(key));
}
static void MirrorMenuFocusStoreTrace(id store,NSString *action,id key,id value) {
    if(!MirrorMenuFocusStoreScope(store,key) || !MirrorMenuFocusBudget([action isEqualToString:@"READ"]?0:3))return;
    @try{
        MirrorMenuProbeAppend([NSString stringWithFormat:@"FOCUS STORE %@ class=%@ key=%@ value=%@ component=%@ materializing=%d state=%@",
            action,MirrorMenuProbeClass(store),MirrorMenuDeepValue(key),MirrorMenuDeepValue(value),
            (value?[MirrorMenuDeepComponents objectForKey:value]:nil)?:@"unmapped",MirrorMenuUpstreamMaterializationDepth>0,MirrorMenuDeepStateKey?:@"none"]);
    }@catch(__unused NSException *exception){}
}
static void MirrorMenuFocusInstallStore(Class cls) {
    if(!cls)return;
    SEL read=NSSelectorFromString(@"bytesForKey:");Method rm=class_getInstanceMethod(cls,read);
    if(MirrorMenuDeepOwn(cls,read) && MirrorMenuDeepExactObjects(rm,"@",1) && MirrorMenuDeepOnce(cls,read)){
        IMP original=method_getImplementation(rm);
        IMP hook=imp_implementationWithBlock(^id(id self,id key){
            id result=((id(*)(id,SEL,id))original)(self,read,key);
            MirrorMenuFocusStoreTrace(self,@"READ",key,result);
            return result;
        });
        InstallHook(cls,read,rm,hook);
        MirrorMenuProbeAppend([NSString stringWithFormat:@"FOCUS installed %@ bytesForKey:",NSStringFromClass(cls)]);
    }
    for(NSString *name in @[@"subscribe:toKey:",@"unsubscribe:fromKey:"]){
        SEL sel=NSSelectorFromString(name);Method m=class_getInstanceMethod(cls,sel);
        if(!MirrorMenuDeepOwn(cls,sel) || !MirrorMenuDeepExactObjects(m,"v",2) || !MirrorMenuDeepOnce(cls,sel))continue;
        IMP original=method_getImplementation(m);
        IMP hook=imp_implementationWithBlock(^(id self,id subscriber,id key){
            MirrorMenuFocusStoreTrace(self,name,key,subscriber);
            ((void(*)(id,SEL,id,id))original)(self,sel,subscriber,key);
        });
        InstallHook(cls,sel,m,hook);
        MirrorMenuProbeAppend([NSString stringWithFormat:@"FOCUS installed %@ %@",NSStringFromClass(cls),name]);
    }
}
static void MirrorMenuFocusObserveStore(id store,NSUInteger depth) {
    if(!store || depth>2 || [MirrorMenuFocusStores containsObject:store])return;
    if(MirrorMenuFocusStores.count>=16)return;
    @try{
        [MirrorMenuFocusStores addObject:store];
        MirrorMenuProbeAppend([NSString stringWithFormat:@"FOCUS LIVE STORE class=%@ depth=%lu",MirrorMenuProbeClass(store),(unsigned long)depth]);
        MirrorMenuDeepInventory([store class]);MirrorMenuFocusInstallStore([store class]);MirrorMenuDeepStoreHooks([store class]);
        // Only the observed object-valued backing link, or its declared read-only getter.
        id backing=MirrorMenuTestRead(store,"_defaultStore");
        if(!backing)backing=MirrorMenuTestRead(store,"_byteStore");
        if(!backing && depth==0)backing=MirrorMenuTestGet(store,@"underlyingStore");
        if(backing && backing!=store){
            NSString *name=MirrorMenuProbeClass(backing);
            MirrorMenuProbeAppend([NSString stringWithFormat:@"FOCUS STORE BACKING %@ -> %@",MirrorMenuProbeClass(store),name]);
            if([name hasPrefix:@"ELM"] || [name hasPrefix:@"YTELM"])MirrorMenuFocusObserveStore(backing,depth+1);
        }
    }@catch(__unused NSException *exception){}
}
static void MirrorMenuFocusContext(id component,NSString *origin) {
    if(!MirrorMenuUpstreamActive() || !MirrorMenuFocusBudget(1))return;
    @try{
        id context=MirrorMenuTestRead(component,"_context");
        id local=MirrorMenuTestRead(component,"_treeLocalContext");
        id element=MirrorMenuTestRead(component,"_element");
        MirrorMenuProbeAppend([NSString stringWithFormat:@"FOCUS CONTEXT %@ component=%@ context=%@ treeLocal=%@ element=%@",
            origin,[MirrorMenuDeepComponents objectForKey:component]?:@"unmapped",MirrorMenuProbeClass(context),MirrorMenuProbeClass(local),MirrorMenuProbeClass(element)]);
        for(id object in @[context?:NSNull.null,local?:NSNull.null,element?:NSNull.null]){
            NSString *name=MirrorMenuProbeClass(object);
            if([name hasPrefix:@"ELM"] || [name hasPrefix:@"YTELM"])
                MirrorMenuDeepInventory([object class]);
        }
    }@catch(__unused NSException *exception){}
}
static void MirrorMenuFocusInstallMaterialization(void) {
    Class cls=NSClassFromString(@"ELMComponent");
    if(!cls)return;
    for(NSString *name in @[@"materializeCell",@"locked_materialize",@"materializeElementWithoutNodeContextLock"]){
        SEL sel=NSSelectorFromString(name);Method m=class_getInstanceMethod(cls,sel);
        if(!MirrorMenuDeepOwn(cls,sel) || !MirrorMenuDeepExactObjects(m,"@",0) || !MirrorMenuDeepOnce(cls,sel))continue;
        IMP original=method_getImplementation(m);
        IMP hook=imp_implementationWithBlock(^id(id self){
            BOOL trace=MirrorMenuUpstreamActive() && (MirrorMenuUpstreamMaterializationDepth || MirrorMenuDeepTracked(self));
            id result=((id(*)(id,SEL))original)(self,sel);
            if(trace && MirrorMenuFocusBudget(1))@try{
                MirrorMenuProbeAppend([NSString stringWithFormat:@"FOCUS GENERATION %@ component=%@ result=%@",name,[MirrorMenuDeepComponents objectForKey:self]?:@"unmapped",MirrorMenuProbeClass(result)]);
                MirrorMenuFocusContext(self,name);
            }@catch(__unused NSException *exception){}
            return result;
        });
        InstallHook(cls,sel,m,hook);
        MirrorMenuProbeAppend([@"FOCUS installed component " stringByAppendingString:name]);
    }
}
// Verified pointer ABI only: exact void return, expected arg count and named struct pointer encoding.
static BOOL MirrorMenuFocusPointerMethod(Method m,unsigned count,BOOL recognizer,BOOL senderState) {
    if(!m || method_getNumberOfArguments(m)!=count+2)return NO;
    char *r=method_copyReturnType(m),*a=method_copyArgumentType(m,2);
    BOOL ok=r && !strcmp(r,"v") && a && !strncmp(a,"r^{Command=",11);
    free(r);free(a);
    unsigned index=3;
    if(recognizer){
        char *b=method_copyArgumentType(m,index++);ok=ok && b && !strcmp(b,"@");free(b);
    }
    if(senderState){
        char *b=method_copyArgumentType(m,index);ok=ok && b && !strncmp(b,"^{SenderState=",14);free(b);
    }
    return ok;
}
static void MirrorMenuFocusCommandTrace(id receiver,NSString *name,BOOL command,BOOL sender) {
    if(!MirrorMenuUpstreamActive() || !MirrorMenuDeepTapDepth || !MirrorMenuFocusBudget(2))return;
    @try{MirrorMenuProbeAppend([NSString stringWithFormat:@"FOCUS COMMAND %@ receiver=%@ commandPresent=%d senderStatePresent=%d",name,MirrorMenuProbeClass(receiver),command,sender]);}
    @catch(__unused NSException *exception){}
}
static void MirrorMenuFocusInstallCommands(void) {
    Class touch=NSClassFromString(@"ELMTouchCommandPropertiesHandler");
    for(NSString *name in @[@"performCommand:forRecognizer:",@"performCommand:forRecognizer:senderState:"]){
        SEL sel=NSSelectorFromString(name);Method m=class_getInstanceMethod(touch,sel);
        BOOL sender=[name hasSuffix:@"senderState:"];
        if(!touch || !MirrorMenuDeepOwn(touch,sel) || !MirrorMenuFocusPointerMethod(m,sender?3:2,YES,sender) || !MirrorMenuDeepOnce(touch,sel))continue;
        IMP original=method_getImplementation(m),hook=NULL;
        if(sender)hook=imp_implementationWithBlock(^(id self,const void *command,id recognizer,void *state){
            MirrorMenuFocusCommandTrace(self,name,command!=NULL,state!=NULL);
            ((void(*)(id,SEL,const void *,id,void *))original)(self,sel,command,recognizer,state);
        });
        else hook=imp_implementationWithBlock(^(id self,const void *command,id recognizer){
            MirrorMenuFocusCommandTrace(self,name,command!=NULL,NO);
            ((void(*)(id,SEL,const void *,id))original)(self,sel,command,recognizer);
        });
        InstallHook(touch,sel,m,hook);MirrorMenuProbeAppend([@"FOCUS installed touch " stringByAppendingString:name]);
    }
    for(NSString *className in @[@"ELMComponent",@"ELMNodeController"]){
        Class cls=NSClassFromString(className);
        for(NSString *name in @[@"handleCommand:",@"handleCommand:additionalSenderState:"]){
            SEL sel=NSSelectorFromString(name);Method m=class_getInstanceMethod(cls,sel);
            BOOL sender=[name hasSuffix:@"additionalSenderState:"];
            if(!cls || !MirrorMenuDeepOwn(cls,sel) || !MirrorMenuFocusPointerMethod(m,sender?2:1,NO,sender) || !MirrorMenuDeepOnce(cls,sel))continue;
            IMP original=method_getImplementation(m),hook=NULL;
            if(sender)hook=imp_implementationWithBlock(^(id self,const void *command,void *state){
                MirrorMenuFocusCommandTrace(self,name,command!=NULL,state!=NULL);
                ((void(*)(id,SEL,const void *,void *))original)(self,sel,command,state);
            });
            else hook=imp_implementationWithBlock(^(id self,const void *command){
                MirrorMenuFocusCommandTrace(self,name,command!=NULL,NO);
                ((void(*)(id,SEL,const void *))original)(self,sel,command);
            });
            InstallHook(cls,sel,m,hook);MirrorMenuProbeAppend([NSString stringWithFormat:@"FOCUS installed %@ %@",className,name]);
        }
    }
    Class resolver=NSClassFromString(@"ELMCommandResolverProxy");
    for(NSString *name in @[@"resolveWithContext:commandContext:",@"resolveWithData:commandData:"]){
        SEL sel=NSSelectorFromString(name);Method m=class_getInstanceMethod(resolver,sel);
        if(!resolver || !MirrorMenuDeepOwn(resolver,sel) || !MirrorMenuDeepExactObjects(m,"@",2) || !MirrorMenuDeepOnce(resolver,sel))continue;
        IMP original=method_getImplementation(m);
        IMP hook=imp_implementationWithBlock(^id(id self,id a,id b){
            id result=((id(*)(id,SEL,id,id))original)(self,sel,a,b);
            if(MirrorMenuUpstreamActive() && MirrorMenuDeepTapDepth && MirrorMenuFocusBudget(2))@try{
                MirrorMenuProbeAppend([NSString stringWithFormat:@"FOCUS RESOLVE %@ input=%@,%@ result=%@",name,MirrorMenuProbeClass(a),MirrorMenuProbeClass(b),MirrorMenuProbeClass(result)]);
            }@catch(__unused NSException *exception){}
            return result;
        });
        InstallHook(resolver,sel,m,hook);MirrorMenuProbeAppend([@"FOCUS installed resolver " stringByAppendingString:name]);
    }
}
static void MirrorMenuFocusArm(void) {
    memset(MirrorMenuFocusCounts,0,sizeof(MirrorMenuFocusCounts));
    if(MirrorMenuFocusStores)return;
    MirrorMenuFocusStores=[NSHashTable hashTableWithOptions:NSPointerFunctionsWeakMemory|NSPointerFunctionsObjectPointerPersonality];
    MirrorMenuFocusKeys=[NSMutableSet set];
    // Inspect known classes and the concrete context/backing classes when observed.
    for(NSString *name in @[@"ELMDefaultStore",@"ELMElement",@"ELMTreeLocalContext",@"ELMView",@"YTELMStoreImpl"]){
        Class cls=NSClassFromString(name);
        if(cls)MirrorMenuDeepInventory(cls);else MirrorMenuProbeAppend([@"FOCUS class absent " stringByAppendingString:name]);
    }
    for(NSString *name in @[@"ELMByteStore",@"ELMContext",@"ELMStoreSubscriber"])
        MirrorMenuDeepProtocol(objc_getProtocol(name.UTF8String),0);
    MirrorMenuFocusInstallStore(NSClassFromString(@"YTELMStoreImpl"));
    MirrorMenuFocusInstallStore(NSClassFromString(@"ELMDefaultStore"));
    MirrorMenuFocusInstallMaterialization();
    MirrorMenuFocusInstallCommands();
    MirrorMenuProbeAppend(@"FOCUS independent store mutation deferred: isolated constructor and ownership not established");
}
