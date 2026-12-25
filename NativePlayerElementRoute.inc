// Focus on observed Elements classes and relevant model types.
static void MirrorMenuElementRouteInventory(void) {
    static BOOL done;if(done)return;done=YES;
    @try{
        for(NSString *name in @[@"ELMElement",@"ELMComponent",@"ELMView",@"YTELMView",
          @"ELMAnimatedVectorNode",@"ELMAnimatedVectorViewObjC",@"ELMAnimatedVectorViewBase",
          @"ELMAnimatedVectorViewFactoryObjC",@"LOTAnimationView",@"YTELMContextImpl",
          @"YTIMenuItemSupportedRenderers",@"YTIElementRenderer",@"ELMPBAnimatedSwitchState",
          @"ELMPBOverflowMenuItemState",@"ELMPBToggleButtonModel"]){
            Class c=NSClassFromString(name);
            if(!c){MirrorMenuProbeAppend([@"ROUTE absent " stringByAppendingString:name]);continue;}
            MirrorMenuProbeDescribeClass(c);
            if([name hasPrefix:@"YTI"] || [name hasPrefix:@"ELMPB"])MirrorMenuTestDescribeSchema(c);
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