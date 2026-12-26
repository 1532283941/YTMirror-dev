// Final, opt-in Elements observations. Only actual services and original calls are observed.
// No template bytes, command contents, private model construction, or Store mutations.
static NSMapTable *MirrorMenuFinalObjects;
static NSHashTable *MirrorMenuFinalContexts;
static NSMutableSet<NSString *> *MirrorMenuFinalClassRoles;
static NSUInteger MirrorMenuFinalObjectCount,MirrorMenuFinalCounts[4],MirrorMenuFinalManualReadDepth;
static BOOL MirrorMenuFinalScope(void){
    return MirrorMenuUpstreamActive() && (MirrorMenuUpstreamMaterializationDepth || MirrorMenuDeepTapDepth);
}
static BOOL MirrorMenuFinalBudget(unsigned route){
    if(!MirrorMenuUpstreamActive() || MirrorMenuFinalCounts[route]>=70)return NO;
    MirrorMenuFinalCounts[route]++;return YES;
}
static NSString *MirrorMenuFinalToken(id value){
    if(!value)return @"nil";
    NSString *token=[MirrorMenuFinalObjects objectForKey:value];
    if(!token && MirrorMenuFinalObjectCount<96){
        token=[NSString stringWithFormat:@"O%lu",(unsigned long)++MirrorMenuFinalObjectCount];
        [MirrorMenuFinalObjects setObject:token forKey:value];
    }
    return token?:@"limit";
}
static void MirrorMenuFinalTrace(id self,NSString *name,unsigned route,id a,id b,id c,id result){
    if(!MirrorMenuUpstreamActive())return;
    @try{
        BOOL scoped=MirrorMenuFinalScope();
        if(!scoped && ![MirrorMenuFinalObjects objectForKey:self])return;
        if(!MirrorMenuFinalBudget(route))return;
        MirrorMenuProbeAppend([NSString stringWithFormat:@"FINAL CALL route=%u scope=%@ %@ %@ args=%@,%@,%@ result=%@",
            route,scoped?@"player-dispatch":@"known-service-window",MirrorMenuProbeClass(self),name,
            MirrorMenuProbeClass(a),MirrorMenuProbeClass(b),MirrorMenuProbeClass(c),MirrorMenuProbeClass(result)]);
    }@catch(__unused NSException *error){}
}
static BOOL MirrorMenuFinalObjectABI(Method m,const char *result,unsigned n){
    if(!m || method_getNumberOfArguments(m)!=n+2)return NO;
    char *r=method_copyReturnType(m);BOOL ok=r && !strcmp(r,result);free(r);
    for(unsigned i=0;ok && i<n;i++){
        char *a=method_copyArgumentType(m,i+2);
        // Blocks are passed as opaque Objective-C objects. Never invoke or retain them.
        ok=a && (!strcmp(a,"@") || (i==n-1 && !strcmp(a,"@?")));free(a);
    }
    return ok;
}
static BOOL MirrorMenuFinalName(NSString *name,unsigned role){
    NSString *s=name.lowercaseString;
    if(role==0)return [s hasPrefix:@"resolve"] || [s hasPrefix:@"templatefor"] || [s hasPrefix:@"loadtemplate"] ||
        [s hasPrefix:@"lookuptemplate"] || [s hasPrefix:@"gettemplate"] || [s hasPrefix:@"fetchtemplate"];
    if(role==1)return [s hasPrefix:@"handlecommand"] || [s hasPrefix:@"dispatch"] ||
        [s hasPrefix:@"sendevent"] || [s hasPrefix:@"executecommand"];
    return [s hasPrefix:@"subscribe"] || [s hasPrefix:@"unsubscribe"] || [s hasPrefix:@"storedidupdate"] ||
        [s hasPrefix:@"transaction"] || [s hasPrefix:@"readtransaction"] || [s hasPrefix:@"writetransaction"];
}
static void MirrorMenuFinalInstallService(Class cls,unsigned role){
    if(!cls || role>2)return;
    NSString *classRole=[NSString stringWithFormat:@"%@/%u",NSStringFromClass(cls),role];
    if([MirrorMenuFinalClassRoles containsObject:classRole] || MirrorMenuFinalClassRoles.count>=20)return;
    [MirrorMenuFinalClassRoles addObject:classRole];
    MirrorMenuDeepInventory(cls);
    unsigned count=0;Method *methods=class_copyMethodList(cls,&count);
    NSUInteger installed=0;
    for(unsigned i=0;i<count && installed<14;i++){
        Method m=methods[i];SEL sel=method_getName(m);NSString *name=NSStringFromSelector(sel);
        if(!MirrorMenuFinalName(name,role))continue;
        unsigned n=method_getNumberOfArguments(m)-2;
        if(n>3)continue;
        BOOL obj=MirrorMenuFinalObjectABI(m,"@",n);
        BOOL noResult=MirrorMenuFinalObjectABI(m,"v",n);
        if(!obj && !noResult){
            MirrorMenuProbeAppend([NSString stringWithFormat:@"FINAL metadata-only %@ %@ ABI=%s",NSStringFromClass(cls),name,method_getTypeEncoding(m)?:"?"]);continue;
        }
        // Do not hook Objective-C method families that return retained or consumed objects.
        if([name hasPrefix:@"init"] || [name hasPrefix:@"new"] || [name hasPrefix:@"copy"] ||
            [name hasPrefix:@"mutableCopy"] || !MirrorMenuDeepOnce(cls,sel))continue;
        IMP original=method_getImplementation(m),hook=NULL;
        if(obj){
            if(n==0)hook=imp_implementationWithBlock(^id(id self){id r=((id(*)(id,SEL))original)(self,sel);MirrorMenuFinalTrace(self,name,role,nil,nil,nil,r);return r;});
            if(n==1)hook=imp_implementationWithBlock(^id(id self,id a){id r=((id(*)(id,SEL,id))original)(self,sel,a);MirrorMenuFinalTrace(self,name,role,a,nil,nil,r);return r;});
            if(n==2)hook=imp_implementationWithBlock(^id(id self,id a,id b){id r=((id(*)(id,SEL,id,id))original)(self,sel,a,b);MirrorMenuFinalTrace(self,name,role,a,b,nil,r);return r;});
            if(n==3)hook=imp_implementationWithBlock(^id(id self,id a,id b,id c){id r=((id(*)(id,SEL,id,id,id))original)(self,sel,a,b,c);MirrorMenuFinalTrace(self,name,role,a,b,c,r);return r;});
        }else{
            if(n==0)hook=imp_implementationWithBlock(^(id self){MirrorMenuFinalTrace(self,name,role,nil,nil,nil,nil);((void(*)(id,SEL))original)(self,sel);});
            if(n==1)hook=imp_implementationWithBlock(^(id self,id a){MirrorMenuFinalTrace(self,name,role,a,nil,nil,nil);((void(*)(id,SEL,id))original)(self,sel,a);});
            if(n==2)hook=imp_implementationWithBlock(^(id self,id a,id b){MirrorMenuFinalTrace(self,name,role,a,b,nil,nil);((void(*)(id,SEL,id,id))original)(self,sel,a,b);});
            if(n==3)hook=imp_implementationWithBlock(^(id self,id a,id b,id c){MirrorMenuFinalTrace(self,name,role,a,b,c,nil);((void(*)(id,SEL,id,id,id))original)(self,sel,a,b,c);});
        }
        if(hook){InstallHook(cls,sel,m,hook);installed++;MirrorMenuProbeAppend([NSString stringWithFormat:@"FINAL installed route=%u %@ %@",role,NSStringFromClass(cls),name]);}
    }
    free(methods);
}
static void MirrorMenuFinalBind(id value,unsigned role,NSString *source,NSUInteger depth){
    if(!value || depth>3 || !MirrorMenuUpstreamActive())return;
    @try{
        NSString *className=MirrorMenuProbeClass(value);
        if(![className hasPrefix:@"ELM"] && ![className hasPrefix:@"YTELM"]){
            if(MirrorMenuFinalBudget(3))MirrorMenuProbeAppend([NSString stringWithFormat:@"FINAL SERVICE %@ class=%@ (not instrumented)",source,className]);
            return;
        }
        BOOL fresh=[MirrorMenuFinalObjects objectForKey:value]==nil;
        NSString *token=MirrorMenuFinalToken(value);
        if(fresh && MirrorMenuFinalBudget(3))MirrorMenuProbeAppend([NSString stringWithFormat:@"FINAL SERVICE %@ token=%@ class=%@ role=%u",source,token,className,role]);
        MirrorMenuFinalInstallService([value class],role);
        // Store wrappers are already identified by the prior live trace. Follow only these typed object ivars.
        if(role==2 && fresh && depth<3){
            id child=nil;
            if([className isEqualToString:@"YTELMStoreImpl"])child=MirrorMenuTestRead(value,"_defaultStore");
            else if([className isEqualToString:@"ELMDefaultStore"])child=MirrorMenuTestRead(value,"_store");
            if(child && child!=value){
                MirrorMenuProbeAppend([NSString stringWithFormat:@"FINAL BACKING %@/%@ -> %@/%@",className,token,MirrorMenuProbeClass(child),MirrorMenuFinalToken(child)]);
                // Binding below must still inspect the child even though it has an identity.
                NSString *childClass=MirrorMenuProbeClass(child);if([childClass hasPrefix:@"ELM"] || [childClass hasPrefix:@"YTELM"])MirrorMenuFinalInstallService([child class],2);
                if([MirrorMenuProbeClass(child) isEqualToString:@"ELMDefaultStore"]){
                    id byteStore=MirrorMenuTestRead(child,"_store");
                    if(byteStore && byteStore!=child && byteStore!=value){
                        NSString *byteToken=MirrorMenuFinalToken(byteStore);
                        MirrorMenuProbeAppend([NSString stringWithFormat:@"FINAL BACKING %@/%@ -> %@/%@",MirrorMenuProbeClass(child),MirrorMenuFinalToken(child),MirrorMenuProbeClass(byteStore),byteToken]);
                        NSString *byteClass=MirrorMenuProbeClass(byteStore);
                        if([byteClass hasPrefix:@"ELM"] || [byteClass hasPrefix:@"YTELM"])MirrorMenuFinalInstallService([byteStore class],2);
                    }
                }
            }
        }
    }@catch(__unused NSException *error){MirrorMenuProbeAppend(@"FINAL service discovery interrupted");}
}
static unsigned MirrorMenuFinalRole(NSString *name){
    if([name isEqualToString:@"templateResolver"])return 0;
    if([name isEqualToString:@"dispatcher"])return 1;
    return 2;
}
static void MirrorMenuFinalGetterTrace(id self,NSString *name,id result){
    if(!MirrorMenuUpstreamActive())return;
    @try{
        if(!MirrorMenuFinalScope() && !MirrorMenuFinalManualReadDepth && ![MirrorMenuFinalContexts containsObject:self])return;
        if(MirrorMenuFinalBudget(3))MirrorMenuProbeAppend([NSString stringWithFormat:@"FINAL CONTEXT GET %@ context=%@ service=%@ source=%@",
            name,MirrorMenuFinalToken(self),MirrorMenuProbeClass(result),MirrorMenuFinalManualReadDepth?@"explicit-read":@"host-call"]);
        MirrorMenuFinalBind(result,MirrorMenuFinalRole(name),name,0);
    }@catch(__unused NSException *error){}
}
static void MirrorMenuFinalInstallContext(Class cls){
    if(!cls)return;
    MirrorMenuDeepInventory(cls);
    for(NSString *name in @[@"templateResolver",@"dispatcher",@"store",@"byteStore"]){
        SEL sel=NSSelectorFromString(name);Method m=class_getInstanceMethod(cls,sel);
        if(!MirrorMenuDeepOwn(cls,sel) || !MirrorMenuDeepExactObjects(m,"@",0) || !MirrorMenuDeepOnce(cls,sel))continue;
        IMP original=method_getImplementation(m);
        IMP hook=imp_implementationWithBlock(^id(id self){
            id result=((id(*)(id,SEL))original)(self,sel);
            MirrorMenuFinalGetterTrace(self,name,result);return result;
        });
        InstallHook(cls,sel,m,hook);MirrorMenuProbeAppend([NSString stringWithFormat:@"FINAL installed context %@ %@",NSStringFromClass(cls),name]);
    }
}
static void MirrorMenuFinalInspectContext(id context,NSString *source){
    if(!context || !MirrorMenuUpstreamActive() || [MirrorMenuFinalContexts containsObject:context] || MirrorMenuFinalContexts.count>=6)return;
    @try{
        NSString *name=MirrorMenuProbeClass(context);
        if(![name isEqualToString:@"YTELMContextImpl"])return;
        [MirrorMenuFinalContexts addObject:context];
        MirrorMenuFinalInstallContext([context class]);
        MirrorMenuProbeAppend([NSString stringWithFormat:@"FINAL LIVE CONTEXT %@ token=%@ class=%@",source,MirrorMenuFinalToken(context),name]);
        for(NSString *field in @[@"templateResolver",@"dispatcher",@"store",@"byteStore"]){
            // These four read-only getter signatures were present on the actual context in 0.4.79.
            SEL sel=NSSelectorFromString(field);Method m=class_getInstanceMethod([context class],sel);
            if(!MirrorMenuDeepExactObjects(m,"@",0))continue;
            MirrorMenuFinalManualReadDepth++;
            @try{
                id result=MirrorMenuTestGet(context,field);
                if(MirrorMenuFinalBudget(3))MirrorMenuProbeAppend([NSString stringWithFormat:@"FINAL EXPLICIT RESULT %@ context=%@ class=%@",field,MirrorMenuFinalToken(context),MirrorMenuProbeClass(result)]);
                MirrorMenuFinalBind(result,MirrorMenuFinalRole(field),field,0);
            }@finally{MirrorMenuFinalManualReadDepth--;}
        }
    }@catch(__unused NSException *error){MirrorMenuProbeAppend(@"FINAL context inspection interrupted");}
}
static void MirrorMenuFinalInspectButton(id button,NSString *source){
    if(!MirrorMenuUpstreamActive() || ![MirrorMenuProbeClass(button) isEqualToString:@"YTMenuItemElementsMDCButton"])return;
    @try{
        id view=MirrorMenuTestRead(button,"_elementView");
        id component=MirrorMenuTestRead(view,"_rootController");
        id context=MirrorMenuTestRead(component,"_context");
        if(!context)context=MirrorMenuTestRead(view,"_context");
        MirrorMenuFinalInspectContext(context,source);
    }@catch(__unused NSException *error){}
}
static void MirrorMenuFinalInspectAction(id action,id responder){
    if(![@[@"YTMainAppVideoPlayerOverlayViewController",@"YTELMView"] containsObject:MirrorMenuProbeClass(responder)])return;
    MirrorMenuFinalInspectButton(MirrorMenuTestRead(action,"_button"),@"native player action");
}
static void MirrorMenuFinalSnapshot(UIView *dialog){
    if(!dialog || !MirrorMenuUpstreamActive())return;
    NSMutableArray<UIView *> *queue=[NSMutableArray arrayWithObject:dialog];NSUInteger examined=0,rows=0;
    while(queue.count && examined++<240 && rows<16){
        UIView *v=queue.lastObject;[queue removeLastObject];
        NSString *name=MirrorMenuProbeClass(v);
        if([name isEqualToString:@"YTMenuItemElementsMDCButton"]){
            rows++;MirrorMenuFinalInspectButton(v,@"visible player menu");
        }else if([name isEqualToString:@"YTMenuItemMDCButton"])rows++;
        for(UIView *child in v.subviews)if(queue.count<240)[queue addObject:child];
    }
    MirrorMenuProbeAppend([NSString stringWithFormat:@"FINAL visible rows=%lu examined=%lu",(unsigned long)rows,(unsigned long)examined]);
}
static void MirrorMenuFinalArm(void){
    memset(MirrorMenuFinalCounts,0,sizeof(MirrorMenuFinalCounts));
    if(MirrorMenuFinalObjects)return;
    MirrorMenuFinalObjects=[NSMapTable mapTableWithKeyOptions:NSPointerFunctionsWeakMemory|NSPointerFunctionsObjectPointerPersonality valueOptions:NSPointerFunctionsStrongMemory];
    MirrorMenuFinalContexts=[NSHashTable hashTableWithOptions:NSPointerFunctionsWeakMemory|NSPointerFunctionsObjectPointerPersonality];
    MirrorMenuFinalClassRoles=[NSMutableSet set];
    for(NSString *name in @[@"ELMTemplateResolver",@"ELMDispatcher",@"ELMByteStore"]){
        Class cls=NSClassFromString(name);Protocol *protocol=objc_getProtocol(name.UTF8String);
        MirrorMenuProbeAppend([NSString stringWithFormat:@"FINAL DECLARATION %@ class=%d protocol=%d",name,cls!=Nil,protocol!=nil]);
        if(cls)MirrorMenuDeepInventory(cls);if(protocol)MirrorMenuDeepProtocol(protocol,0);
    }
    MirrorMenuFinalInstallContext(NSClassFromString(@"YTELMContextImpl"));
    MirrorMenuFinalInstallService(NSClassFromString(@"ELMTemplateResolver"),0);
    MirrorMenuFinalInstallService(NSClassFromString(@"YTELMDispatcher"),1);
    MirrorMenuFinalInstallService(NSClassFromString(@"ELMByteStore"),2);
    MirrorMenuFinalInstallService(NSClassFromString(@"ELMDefaultStore"),2);
    MirrorMenuProbeAppend(@"FINAL no native store creation or mutation; constructor and isolation are not yet established");
}
