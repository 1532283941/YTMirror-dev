// Read-only Elements route diagnostics; only while manually capturing existing menus.
static void MirrorMenuElementRouteInventory(void) {
    static BOOL done;if(done)return;done=YES;
    @try{
        for(NSString *name in @[@"ABCSwitch",@"LOTAnimatedControl",@"YTIMenuItemSupportedRenderers",
             @"YTIToggleMenuServiceItemRenderer",@"YTIMenuToggleServiceItemRenderer",@"YTIToggleButtonViewModel",
             @"YTSettingsPickerViewMenuViewModelBuilder",@"ELMPBOverflowMenuItemState",@"ELMPBAnimatedSwitchState"]){
            Class c=NSClassFromString(name);
            if(!c){MirrorMenuProbeAppend([NSString stringWithFormat:@"ROUTE candidate absent %@",name]);continue;}
            MirrorMenuProbeDescribeClass(c);
            if([name hasPrefix:@"YTI"] || [name hasPrefix:@"ELMPB"])MirrorMenuTestDescribeSchema(c);
        }
        // Candidate names and signatures only; do not call unobserved factories.
        unsigned count=0;Class *classes=objc_copyClassList(&count);
        NSMutableArray<NSString *> *names=[NSMutableArray array];
        for(unsigned i=0;i<count;i++){
            NSString *name=NSStringFromClass(classes[i]),*n=name.lowercaseString;
            if(!MirrorMenuProbeHostClass(classes[i]))continue;
            BOOL menu=[n containsString:@"menu"] || [n containsString:@"actionsheet"] || [n containsString:@"listoption"];
            BOOL elm=[n hasPrefix:@"elm"] || [n hasPrefix:@"ytelm"];
            BOOL toggle=[n containsString:@"toggle"] || [n containsString:@"switch"];
            if((menu && toggle) || (elm && (toggle || [n containsString:@"animatedvector"] || [n containsString:@"materializ"]))) [names addObject:name];
        }
        free(classes);
        [names sortUsingSelector:@selector(compare:)];
        MirrorMenuProbeAppend([NSString stringWithFormat:@"ROUTE candidates=%lu",(unsigned long)names.count]);
        NSUInteger seen=0;
        for(NSString *n in names){
            if(seen++>=32)break;
            Class c=NSClassFromString(n);MirrorMenuProbeAppend([NSString stringWithFormat:@"  ROUTE candidate %@",n]);
            MirrorMenuProbeDescribeClass(c);
            if([n hasPrefix:@"ELMPB"] || [n hasPrefix:@"YTI"])MirrorMenuTestDescribeSchema(c);
        }
    }@catch(__unused NSException *e){MirrorMenuProbeAppend(@"ROUTE inventory interrupted");}
}
static void MirrorMenuElementRouteWrapper(id item,NSUInteger index) {
    if(![MirrorMenuProbeClass(item) isEqualToString:@"YTIMenuItemSupportedRenderers"])return;
    for(NSString *field in @[@"elementRenderer",@"toggleMenuServiceItemRenderer",@"menuServiceItemRenderer",@"menuNavigationItemRenderer",
          @"menuConditionalServiceItemRenderer",@"menuConditionalNavigationItemRenderer"]){
        NSString *has=[NSString stringWithFormat:@"has%@%@",[[field substringToIndex:1] uppercaseString],[field substringFromIndex:1]];
        long long present=0;
        if(!MirrorMenuTestScalar(item,has,&present) || !present)continue;
        id child=MirrorMenuTestGet(item,field);
        MirrorMenuProbeAppend([NSString stringWithFormat:@"ROUTE wrapper[%lu] %@ -> %@",(unsigned long)index,field,MirrorMenuProbeClass(child)]);
        MirrorMenuTestDescribeModel(child,0);
    }
}
static void MirrorMenuElementRouteNodes(id elementView,NSUInteger row) {
    id root=MirrorMenuTestRead(elementView,"_rootNode");
    Class nodeClass=NSClassFromString(@"ASDisplayNode");
    if(!nodeClass || ![root isKindOfClass:nodeClass])return;
    NSMutableArray *queue=[NSMutableArray arrayWithObject:root];NSMutableArray *depths=[NSMutableArray arrayWithObject:@0];
    NSHashTable *seen=[NSHashTable hashTableWithOptions:NSPointerFunctionsObjectPointerPersonality];
    NSUInteger visited=0;
    MirrorMenuProbeAppend([NSString stringWithFormat:@"ROUTE switch row=%lu node tree",(unsigned long)row]);
    while(queue.count && visited<36){
        id node=queue.firstObject;[queue removeObjectAtIndex:0];NSUInteger depth=[depths.firstObject unsignedIntegerValue];[depths removeObjectAtIndex:0];
        if([seen containsObject:node])continue;[seen addObject:node];visited++;
        NSString *name=MirrorMenuProbeClass(node);
        MirrorMenuProbeAppend([NSString stringWithFormat:@"  ROUTE NODE depth=%lu class=%@",(unsigned long)depth,name]);
        MirrorMenuProbeDescribeClass([node class]);
        // Inspect only already present, explicitly object-typed fields; never materialize a view or model.
        for(NSString *field in @[@"_model",@"_viewModel",@"_state",@"_switchState",@"_toggleState",@"_controller",@"_element",@"_context",@"_animatedVectorView"]){
            id obj=MirrorMenuTestRead(node,field.UTF8String);
            if(!obj)continue;
            MirrorMenuProbeAppend([NSString stringWithFormat:@"    ROUTE NODE LINK %@ -> %@",field,MirrorMenuProbeClass(obj)]);
            if([field isEqualToString:@"_context"] || [field isEqualToString:@"_controller"])MirrorMenuProbeDescribeClass([obj class]);
            MirrorMenuTestDescribeModel(obj,0);
        }
        for(NSString *field in @[@"isOn",@"isSelected",@"isToggled",@"isVisible",@"disableAnimation"]){
            long long value=0;
            if(MirrorMenuTestScalar(node,field,&value))MirrorMenuProbeAppend([NSString stringWithFormat:@"    ROUTE NODE STATE %@=%lld",field,value]);
        }
        if(depth>=6)continue;
        id children=MirrorMenuTestGet(node,@"subnodes");
        if([children isKindOfClass:NSArray.class])for(id child in (NSArray *)children){
            if(queue.count>=36)break;if(![child isKindOfClass:nodeClass])continue;[queue addObject:child];[depths addObject:@(depth+1)];
        }
    }
    MirrorMenuProbeAppend([NSString stringWithFormat:@"ROUTE node count=%lu",(unsigned long)visited]);
}