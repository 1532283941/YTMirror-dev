// Opt-in schema/model inspection. No serialization, raw text, URLs, commands or payload bytes.
static NSMutableSet<NSString *> *MirrorMenuTestSchemaSeen;
static NSMutableSet<NSString *> *MirrorMenuTestModelSeen;

static BOOL MirrorMenuTestScalar(id object,NSString *name,long long *value) {
    if(!object || !value) return NO;
    SEL sel=NSSelectorFromString(name);
    Method m=class_getInstanceMethod([object class],sel);
    if(!m || method_getNumberOfArguments(m)!=2) return NO;
    char *encoding=method_copyReturnType(m);
    char type=encoding?encoding[0]:0;free(encoding);
    switch(type) {
        case 'B': *value=((BOOL(*)(id,SEL))objc_msgSend)(object,sel);return YES;
        case 'c': *value=((signed char(*)(id,SEL))objc_msgSend)(object,sel);return YES;
        case 'C': *value=((unsigned char(*)(id,SEL))objc_msgSend)(object,sel);return YES;
        case 'i': *value=((int(*)(id,SEL))objc_msgSend)(object,sel);return YES;
        case 'I': *value=((unsigned int(*)(id,SEL))objc_msgSend)(object,sel);return YES;
        case 'q': *value=((long long(*)(id,SEL))objc_msgSend)(object,sel);return YES;
        case 'Q': *value=(long long)((unsigned long long(*)(id,SEL))objc_msgSend)(object,sel);return YES;
        default:return NO;
    }
}
static NSArray *MirrorMenuTestSchemaFields(Class cls) {
    Class messageClass=NSClassFromString(@"GPBMessage");
    if(!cls || !messageClass || ![cls isSubclassOfClass:messageClass]) return nil;
    SEL sel=NSSelectorFromString(@"descriptor");
    if(!MirrorMenuTestMethodMatches(class_getClassMethod(cls,sel),'@',"")) return nil;
    id descriptor=((id(*)(id,SEL))objc_msgSend)(cls,sel);
    if(!descriptor || ![MirrorMenuProbeClass(descriptor) containsString:@"Descriptor"]) return nil;
    id fields=MirrorMenuTestGet(descriptor,@"fields");
    return [fields isKindOfClass:NSArray.class]?fields:nil;
}
static void MirrorMenuTestDescribeSchema(Class cls) {
    if(!cls) return;
    if(!MirrorMenuTestSchemaSeen) MirrorMenuTestSchemaSeen=[NSMutableSet set];
    NSString *name=NSStringFromClass(cls);
    if([MirrorMenuTestSchemaSeen containsObject:name] || MirrorMenuTestSchemaSeen.count>=60) return;
    [MirrorMenuTestSchemaSeen addObject:name];
    NSArray *fields=MirrorMenuTestSchemaFields(cls);
    if(!fields) {
        MirrorMenuProbeAppend([NSString stringWithFormat:@"SCHEMA %@ unavailable",name]);
        return;
    }
    MirrorMenuProbeAppend([NSString stringWithFormat:@"SCHEMA %@ fields=%lu",name,(unsigned long)fields.count]);
    NSUInteger shown=0;
    for(id field in fields) {
        if(shown++>=55) break;
        if(![MirrorMenuProbeClass(field) containsString:@"FieldDescriptor"]) continue;
        id nameValue=MirrorMenuTestGet(field,@"name");
        if(![nameValue isKindOfClass:NSString.class]) continue;
        long long number=0,type=0;
        BOOL hasNumber=MirrorMenuTestScalar(field,@"number",&number);
        BOOL hasType=MirrorMenuTestScalar(field,@"dataType",&type);
        MirrorMenuProbeAppend([NSString stringWithFormat:@"  schema field %@ number=%@ type=%@",nameValue,
            hasNumber?@(number):@"?",hasType?@(type):@"?"]);
    }
}
static BOOL MirrorMenuTestStateName(NSString *name) {
    NSString *lower=name.lowercaseString;
    return [@[@"on",@"ison",@"checked",@"ischecked",@"selected",@"isselected",@"enabled",@"isenabled",
        @"toggled",@"istoggled",@"state",@"switchstate",@"togglestate",@"checkedstate",@"isactive"] containsObject:lower];
}
static BOOL MirrorMenuTestNestedName(NSString *name) {
    NSString *n=name.lowercaseString;
    if([n containsString:@"command"] || [n containsString:@"endpoint"] || [n containsString:@"text"] ||
        [n containsString:@"title"] || [n containsString:@"logging"] || [n containsString:@"tracking"] ||
        [n containsString:@"url"] || [n containsString:@"image"]) return NO;
    return [n containsString:@"switch"] || [n containsString:@"toggle"] ||
        [@[@"element",@"elementdata",@"model",@"buttonmodel",@"component",@"content",@"data",@"state"] containsObject:n];
}
static void MirrorMenuTestDescribeModel(id model,NSUInteger depth) {
    if(!model || depth>3) return;
    if(!MirrorMenuTestModelSeen) MirrorMenuTestModelSeen=[NSMutableSet set];
    NSString *key=[NSString stringWithFormat:@"%p",(__bridge void *)model];
    if([MirrorMenuTestModelSeen containsObject:key] || MirrorMenuTestModelSeen.count>=100) return;
    [MirrorMenuTestModelSeen addObject:key];
    if([model isKindOfClass:NSData.class]) {
        MirrorMenuProbeAppend([NSString stringWithFormat:@"MODEL bytes class=%@ length=%lu (content omitted)",MirrorMenuProbeClass(model),(unsigned long)[(NSData *)model length]]);
        return;
    }
    Class messageClass=NSClassFromString(@"GPBMessage");
    if(!messageClass || ![model isKindOfClass:messageClass]) return;
    MirrorMenuProbeAppend([NSString stringWithFormat:@"MODEL %@ #%@ depth=%lu",MirrorMenuProbeClass(model),key,(unsigned long)depth]);
    MirrorMenuTestDescribeSchema([model class]);
    NSArray *fields=MirrorMenuTestSchemaFields([model class]);
    NSUInteger shown=0;
    for(id field in fields) {
        if(shown>=16) break;
        if(![MirrorMenuProbeClass(field) containsString:@"FieldDescriptor"]) continue;
        id value=MirrorMenuTestGet(field,@"name");
        if(![value isKindOfClass:NSString.class] || ![value length]) continue;
        NSString *name=value;
        BOOL state=MirrorMenuTestStateName(name), nested=MirrorMenuTestNestedName(name);
        if(!state && !nested) continue;
        NSString *has=[NSString stringWithFormat:@"has%@%@",[[name substringToIndex:1] uppercaseString],[name substringFromIndex:1]];
        long long present=0;
        BOOL hasPresence=MirrorMenuTestScalar(model,has,&present);
        if(hasPresence && !present) continue;
        if(state) {
            long long scalar=0;
            if(MirrorMenuTestScalar(model,name,&scalar)) {
                MirrorMenuProbeAppend([NSString stringWithFormat:@"  MODEL STATE %@=%lld",name,scalar]);shown++;continue;
            }
        }
        // Do not request arbitrary unset message fields, which could instantiate a default message.
        if(nested && hasPresence && present && depth<3) {
            id child=MirrorMenuTestGet(model,name);
            if(child && ([child isKindOfClass:messageClass] || [child isKindOfClass:NSData.class])) {
                MirrorMenuProbeAppend([NSString stringWithFormat:@"  MODEL LINK %@ -> %@",name,MirrorMenuProbeClass(child)]);
                shown++;MirrorMenuTestDescribeModel(child,depth+1);
            }
        }
    }
}
static void MirrorMenuTestDescribeTargetSchemas(void) {
    if(!MirrorMenuTestModelSeen) MirrorMenuTestModelSeen=[NSMutableSet set];
    [MirrorMenuTestModelSeen removeAllObjects];
    @try {
        for(NSString *name in @[@"YTIElementRenderer",@"ELMPBAnimatedSwitchState",@"ELMPBToggleButtonModel",
            @"ELMPBOverflowMenuItemState",@"YTIMenuServiceItemRenderer",@"YTIMenuNavigationItemRenderer"]) {
            MirrorMenuTestDescribeSchema(NSClassFromString(name));
        }
    } @catch(__unused NSException *error) {MirrorMenuProbeAppend(@"Target schema inspection interrupted");}
}
static void MirrorMenuTestDescribeRenderer(id renderer) {
    if(![MirrorMenuProbeClass(renderer) isEqualToString:@"YTIElementRenderer"]) return;
    // This getter was identified in 0.4.69. Report only type and structural model information.
    long long present=0;
    if(!MirrorMenuTestScalar(renderer,@"hasElementData",&present) || !present) {
        MirrorMenuProbeAppend(@"ELEMENT DATA absent or presence getter unavailable");return;
    }
    id data=MirrorMenuTestGet(renderer,@"elementData");
    MirrorMenuProbeAppend([NSString stringWithFormat:@"ELEMENT DATA renderer=#%p class=%@",(__bridge void *)renderer,MirrorMenuProbeClass(data)]);
    MirrorMenuTestDescribeModel(renderer,0);
    MirrorMenuTestDescribeModel(data,0);
}