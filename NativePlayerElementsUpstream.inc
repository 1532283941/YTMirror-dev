// Development-only. Exact, ABI-checked observers; host methods always run unchanged.
// Separate quotas prevent repeated helper lookups from hiding state updates.
static void MirrorMenuDeepStore(id store);
static NSString *MirrorMenuDeepStateBegin(id key);
static void MirrorMenuDeepStateEnd(NSString *previous);
static NSUInteger MirrorMenuUpstreamBuildEvents,MirrorMenuUpstreamStateEvents,MirrorMenuUpstreamHelperEvents;
static NSUInteger MirrorMenuUpstreamFactoryArrays,MirrorMenuUpstreamProcessorEvents,MirrorMenuUpstreamMaterializationDepth;
static NSMutableDictionary<NSString *,NSNumber *> *MirrorMenuUpstreamAliases;
static NSMutableSet<NSString *> *MirrorMenuUpstreamHelperSeen;
static BOOL MirrorMenuUpstreamActive(void) {
    return NSThread.isMainThread && MirrorMenuProbeArmedWindow &&
        CFAbsoluteTimeGetCurrent()<MirrorMenuProbeUntil;
}
// Equality tokens only. Never export the actual identifier, template URI or entity key.
static NSString *MirrorMenuUpstreamAlias(id value) {
    if(![value isKindOfClass:NSString.class] || ![value length] || [value length]>512)return @"none";
    if(!MirrorMenuUpstreamAliases)MirrorMenuUpstreamAliases=[NSMutableDictionary dictionary];
    NSNumber *token=MirrorMenuUpstreamAliases[value];
    if(!token && MirrorMenuUpstreamAliases.count<128){
        token=@(MirrorMenuUpstreamAliases.count+1);MirrorMenuUpstreamAliases[[value copy]]=token;
    }
    return token?[NSString stringWithFormat:@"K%@",token]:@"limit";
}
static NSString *MirrorMenuUpstreamRendererAlias(id renderer) {
    if(![MirrorMenuProbeClass(renderer) isEqualToString:@"YTIElementRenderer"])return @"none";
    long long present=0;
    if(!MirrorMenuTestScalar(renderer,@"hasCompatibilityOptions",&present) || !present)return @"no-options";
    id options=MirrorMenuTestGet(renderer,@"compatibilityOptions");
    if(![MirrorMenuProbeClass(options) isEqualToString:@"YTIElementRendererCompatibilityOptions"])return @"other-options";
    id extension=MirrorMenuTestGet(options,@"elementsRendererMenuItemExtension");
    if(![MirrorMenuProbeClass(extension) isEqualToString:@"YTIMenuItemSupportedRenderersElementRendererCompatibilityOptionsExtension"])return @"no-extension";
    return MirrorMenuUpstreamAlias(MirrorMenuTestGet(extension,@"menuItemIdentifier"));
}
static id MirrorMenuUpstreamElement(id wrapper) {
    if([MirrorMenuProbeClass(wrapper) isEqualToString:@"YTIElementRenderer"])return wrapper;
    if(![MirrorMenuProbeClass(wrapper) isEqualToString:@"YTIMenuItemSupportedRenderers"])return nil;
    long long present=0;
    return MirrorMenuTestScalar(wrapper,@"hasElementRenderer",&present) && present?MirrorMenuTestGet(wrapper,@"elementRenderer"):nil;
}
static void MirrorMenuUpstreamRoot(id root,NSString *stage) {
    @try{
        NSString *cls=MirrorMenuProbeClass(root);
        id items=root;
        if([cls isEqualToString:@"YTIMenuRenderer"])items=MirrorMenuTestGet(root,@"itemsArray");
        if(![items isKindOfClass:NSArray.class]){
            MirrorMenuProbeAppend([NSString stringWithFormat:@"ELEMENTS ROOT %@ class=%@",stage,cls]);return;
        }
        MirrorMenuProbeAppend([NSString stringWithFormat:@"ELEMENTS ROOT %@ class=%@ items=%lu",stage,cls,(unsigned long)[items count]]);
        NSUInteger index=0;
        for(id wrapper in (NSArray *)items){
            if(index>=16)break;
            id element=MirrorMenuUpstreamElement(wrapper);
            NSString *alias=MirrorMenuUpstreamRendererAlias(element);
            long long present=0;id data=nil;
            if(element && MirrorMenuTestScalar(element,@"hasElementData",&present) && present)data=MirrorMenuTestGet(element,@"elementData");
            MirrorMenuProbeAppend([NSString stringWithFormat:@"  ELEMENTS ITEM %lu wrapper=%@ renderer=%@ extensionID=%@ bytes=%lu",
                (unsigned long)index++,MirrorMenuProbeClass(wrapper),MirrorMenuProbeClass(element),alias,
                (unsigned long)([data isKindOfClass:NSData.class]?[data length]:0)]);
        }
    }@catch(__unused NSException *error){MirrorMenuProbeAppend(@"ELEMENTS root observation interrupted");}
}
static void MirrorMenuUpstreamState(id value,NSString *stage) {
    @try{
        MirrorMenuProbeAppend([NSString stringWithFormat:@"  STATE MODEL %@ class=%@",stage,MirrorMenuProbeClass(value)]);
        for(NSString *field in @[@"selected",@"isSelected",@"isToggled",@"disableAnimation",@"isVisible",@"isAvailable",@"isHighlighted",@"isDisabled"]){
            long long scalar=0;
            NSString *has=[NSString stringWithFormat:@"has%@%@",[[field substringToIndex:1] uppercaseString],[field substringFromIndex:1]];
            long long present=0;
            if(MirrorMenuTestScalar(value,has,&present) && !present)continue;
            if(MirrorMenuTestScalar(value,field,&scalar))MirrorMenuProbeAppend([NSString stringWithFormat:@"    STATE %@=%lld",field,scalar]);
        }
        Class message=NSClassFromString(@"GPBMessage");
        if(message && [value isKindOfClass:message])MirrorMenuTestDescribeSchema([value class]);
    }@catch(__unused NSException *error){MirrorMenuProbeAppend(@"STATE observation interrupted");}
}
static void MirrorMenuUpstreamStore(id controller) {
    @try{
        id store=MirrorMenuTestRead(controller,"_elementsStore");
        MirrorMenuProbeAppend([NSString stringWithFormat:@"ELEMENTS STORE class=%@",MirrorMenuProbeClass(store)]);
        if(store){MirrorMenuProbeDescribeClass([store class]);MirrorMenuDeepStore(store);}
    }@catch(__unused NSException *error){MirrorMenuProbeAppend(@"ELEMENTS store observation interrupted");}
}
static void MirrorMenuUpstreamFactory(id renderer,id responder,SEL selector) {
    if(!MirrorMenuUpstreamActive() || MirrorMenuUpstreamFactoryArrays>=8)return;
    if(![NSStringFromSelector(selector) isEqualToString:@"actionsForRenderers:fromView:entry:shouldLogItems:firstResponder:"])return;
    if(![@[@"YTMainAppVideoPlayerOverlayViewController",@"YTELMView"] containsObject:MirrorMenuProbeClass(responder)])return;
    MirrorMenuUpstreamFactoryArrays++;
    MirrorMenuUpstreamRoot(renderer,@"action-array");
}
static BOOL MirrorMenuUpstreamEnterMaterialization(id responder) {
    if(!MirrorMenuUpstreamActive() || ![@[@"YTMainAppVideoPlayerOverlayViewController",@"YTELMView"] containsObject:MirrorMenuProbeClass(responder)])return NO;
    MirrorMenuUpstreamMaterializationDepth++;return YES;
}
static void MirrorMenuUpstreamLeaveMaterialization(BOOL entered) {
    if(entered && MirrorMenuUpstreamMaterializationDepth)MirrorMenuUpstreamMaterializationDepth--;
}
static void MirrorMenuUpstreamInstallBuild(void) {
    Class builder=NSClassFromString(@"YTPlayerOverflowMenuBuilder");
    SEL sel=NSSelectorFromString(@"buildWithOptions:");
    Method method=class_getInstanceMethod(builder,sel);
    if(!MirrorMenuTestMethodMatches(method,'@',"@")){MirrorMenuProbeAppend(@"ELEMENTS build signature unavailable");return;}
    IMP original=method_getImplementation(method);
    IMP hook=imp_implementationWithBlock(^id(id self,id options){
        BOOL trace=MirrorMenuUpstreamActive() && MirrorMenuUpstreamBuildEvents++<12;
        if(trace)@try{
            MirrorMenuProbeAppend([NSString stringWithFormat:@"ELEMENTS BUILD options=%@",MirrorMenuProbeClass(options)]);
            if(options)MirrorMenuProbeDescribeClass([options class]);
        }@catch(__unused NSException *error){}
        id result=((id(*)(id,SEL,id))original)(self,sel,options);
        if(trace)MirrorMenuUpstreamRoot(result,@"build result");
        return result;
    });
    InstallHook(builder,sel,method,hook);
    MirrorMenuProbeAppend(@"ELEMENTS installed buildWithOptions:");
}
static void MirrorMenuUpstreamInstallState(void) {
    Class controller=NSClassFromString(@"YTPlayerOverflowMenuController");
    if(!controller)return;
    for(NSString *name in @[@"updateWithClientSideValuesWithMenuRenderer:options:",
        @"updateOverflowMenuItemState:forMenuItemIdentifier:",@"updateOverflowMenuItemSwitchButtonState:forMenuItemIdentifier:"]){
        SEL sel=NSSelectorFromString(name);Method m=class_getInstanceMethod(controller,sel);
        if(!MirrorMenuTestMethodMatches(m,'v',"@@")){MirrorMenuProbeAppend([@"ELEMENTS state signature unavailable " stringByAppendingString:name]);continue;}
        IMP original=method_getImplementation(m);
        BOOL rootUpdate=[name isEqualToString:@"updateWithClientSideValuesWithMenuRenderer:options:"];
        IMP hook=imp_implementationWithBlock(^(id self,id a,id b){
            BOOL trace=MirrorMenuUpstreamActive() && MirrorMenuUpstreamStateEvents++<48;
            if(trace)@try{
                MirrorMenuProbeAppend([NSString stringWithFormat:@"ELEMENTS UPDATE %@ first=%@ second=%@ key=%@",
                    name,MirrorMenuProbeClass(a),MirrorMenuProbeClass(b),rootUpdate?@"n/a":MirrorMenuUpstreamAlias(b)]);
                MirrorMenuUpstreamStore(self);
                if(rootUpdate)MirrorMenuUpstreamRoot(a,@"client pre");else MirrorMenuUpstreamState(a,@"before dispatch");
            }@catch(__unused NSException *error){}
            NSString *previous=rootUpdate?nil:MirrorMenuDeepStateBegin(b);
            @try{((void(*)(id,SEL,id,id))original)(self,sel,a,b);}
            @finally{MirrorMenuDeepStateEnd(previous);}
            if(trace && rootUpdate)MirrorMenuUpstreamRoot(a,@"client post");
        });
        InstallHook(controller,sel,m,hook);
        MirrorMenuProbeAppend([@"ELEMENTS installed " stringByAppendingString:name]);
    }
    SEL loopSel=NSSelectorFromString(@"updateSingleLoopItemItemForMenuRenderer:withAnimation:");
    Method loopMethod=class_getInstanceMethod(controller,loopSel);
    if(MirrorMenuTestMethodMatches(loopMethod,'v',"@B")){
        IMP original=method_getImplementation(loopMethod);
        IMP hook=imp_implementationWithBlock(^(id self,id renderer,BOOL animate){
            BOOL trace=MirrorMenuUpstreamActive() && MirrorMenuUpstreamStateEvents++<48;
            if(trace)@try{
                MirrorMenuProbeAppend([NSString stringWithFormat:@"ELEMENTS LOOP UPDATE animate=%d",animate]);
                MirrorMenuUpstreamStore(self);MirrorMenuUpstreamRoot(renderer,@"loop pre");
            }@catch(__unused NSException *error){}
            ((void(*)(id,SEL,id,BOOL))original)(self,loopSel,renderer,animate);
            if(trace)MirrorMenuUpstreamRoot(renderer,@"loop post");
        });
        InstallHook(controller,loopSel,loopMethod,hook);
        MirrorMenuProbeAppend(@"ELEMENTS installed updateSingleLoopItemItemForMenuRenderer:withAnimation:");
    }else MirrorMenuProbeAppend(@"ELEMENTS loop update signature unavailable");
}
static void MirrorMenuUpstreamInstallHelper(void) {
    Class helper=NSClassFromString(@"YTPlayerOverflowMenuHelper");
    SEL sel=NSSelectorFromString(@"menuItemIdentifierForRenderer:");
    Method m=class_getClassMethod(helper,sel);
    if(!MirrorMenuTestMethodMatches(m,'@',"@")){MirrorMenuProbeAppend(@"ELEMENTS helper signature unavailable");return;}
    IMP original=method_getImplementation(m);
    IMP hook=imp_implementationWithBlock(^id(id self,id wrapper){
        id result=((id(*)(id,SEL,id))original)(self,sel,wrapper);
        if(MirrorMenuUpstreamActive() && MirrorMenuUpstreamHelperEvents<24)@try{
            NSString *helperID=MirrorMenuUpstreamAlias(result);
            NSString *extensionID=MirrorMenuUpstreamRendererAlias(MirrorMenuUpstreamElement(wrapper));
            NSString *key=[NSString stringWithFormat:@"%@/%@",helperID,extensionID];
            if(![MirrorMenuUpstreamHelperSeen containsObject:key]){
                [MirrorMenuUpstreamHelperSeen addObject:key];MirrorMenuUpstreamHelperEvents++;
                MirrorMenuProbeAppend([NSString stringWithFormat:@"ELEMENTS ID helper=%@ extension=%@ match=%d",helperID,extensionID,
                    [helperID hasPrefix:@"K"] && [helperID isEqualToString:extensionID]]);
            }
        }@catch(__unused NSException *error){}
        return result;
    });
    InstallHook(object_getClass(helper),sel,m,hook);
    MirrorMenuProbeAppend(@"ELEMENTS installed menuItemIdentifierForRenderer:");
}
static void MirrorMenuUpstreamInstallProcessor(void) {
    Class processor=NSClassFromString(@"ELMNNodeTreeProcessor");
    SEL sel=NSSelectorFromString(@"updateElementData:withSize:");
    Method m=class_getInstanceMethod(processor,sel);
    if(!MirrorMenuTestMethodMatches(m,'v',"@{")){MirrorMenuProbeAppend(@"ELEMENTS processor signature unavailable");return;}
    char *encoding=method_copyArgumentType(m,3);
    BOOL valid=encoding && !strcmp(encoding,@encode(CGSize));free(encoding);
    if(!valid){MirrorMenuProbeAppend(@"ELEMENTS processor CGSize ABI unavailable");return;}
    IMP original=method_getImplementation(m);
    IMP hook=imp_implementationWithBlock(^(id self,id data,CGSize size){
        if(MirrorMenuUpstreamActive() && MirrorMenuUpstreamMaterializationDepth && MirrorMenuUpstreamProcessorEvents++<24)@try{
            MirrorMenuProbeAppend([NSString stringWithFormat:@"ELEMENTS PROCESSOR data=%@ bytes=%lu size=%@",
                MirrorMenuProbeClass(data),(unsigned long)([data isKindOfClass:NSData.class]?[data length]:0),NSStringFromCGSize(size)]);
        }@catch(__unused NSException *error){}
        ((void(*)(id,SEL,id,CGSize))original)(self,sel,data,size);
    });
    InstallHook(processor,sel,m,hook);
    MirrorMenuProbeAppend(@"ELEMENTS installed scoped updateElementData:withSize:");
}
static void MirrorMenuUpstreamArm(void) {
    MirrorMenuUpstreamBuildEvents=0;MirrorMenuUpstreamStateEvents=0;MirrorMenuUpstreamHelperEvents=0;
    MirrorMenuUpstreamFactoryArrays=0;MirrorMenuUpstreamProcessorEvents=0;
    if(!MirrorMenuUpstreamHelperSeen)MirrorMenuUpstreamHelperSeen=[NSMutableSet set];
    [MirrorMenuUpstreamHelperSeen removeAllObjects];
    static BOOL done;if(done)return;done=YES;
    for(NSString *name in @[@"YTPlayerOverflowMenuBuilder",@"YTPlayerOverflowMenuController",@"YTPlayerOverflowMenuHelper",
        @"YTIElementRendererCompatibilityOptions",@"YTIMenuItemSupportedRenderersElementRendererCompatibilityOptionsExtension",
        @"ELMNNodeTreeProcessor",@"ELMNodeFactory",@"ELMNodeController",@"ELMTouchCommandPropertiesHandler",
        @"ELMPBShowActionSheetCommand",@"ELMPBUpdateActionSheetCommand"]){
        Class cls=NSClassFromString(name);
        if(!cls){MirrorMenuProbeAppend([@"ELEMENTS absent " stringByAppendingString:name]);continue;}
        MirrorMenuProbeDescribeClass(cls);
        if([name hasPrefix:@"YTI"] || [name hasPrefix:@"ELMPB"])MirrorMenuTestDescribeSchema(cls);
    }
    MirrorMenuUpstreamInstallBuild();MirrorMenuUpstreamInstallState();MirrorMenuUpstreamInstallHelper();MirrorMenuUpstreamInstallProcessor();
}