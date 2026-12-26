#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>
#import <objc/message.h>

static char StateKey;
static Class PlayerClass;
static Class ControlsClass;

@interface YTMirrorTransform : NSObject
@property CATransform3D original;
@property CATransform3D applied;
@end
@implementation YTMirrorTransform
@end

@interface YTMirrorState : NSObject
@property (nonatomic, strong) NSMapTable<CALayer *, YTMirrorTransform *> *transforms;
@end
@implementation YTMirrorState
@end

static void SetSurfaceTransform(CALayer *surface, CATransform3D transform) {
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    surface.transform = transform;
    [CATransaction commit];
}

static void CollectRenderers(UIView *view, NSMutableArray<CALayer *> *layers) {
    if ([view isKindOfClass:ControlsClass] ||
        [NSStringFromClass(view.class) isEqualToString:@"YTMainAppVideoPlayerOverlayView"]) return;
    NSString *name = NSStringFromClass(view.class);
    BOOL renderer = [name isEqualToString:@"MLHAMSBDLSampleBufferRenderingView"] ||
                    [name isEqualToString:@"MLHAMIOSurfaceMainThreadRenderingView"];
    if (renderer && !CGRectIsEmpty(view.bounds)) {
        [layers addObject:view.layer];
        return;
    }
    for (UIView *child in view.subviews) CollectRenderers(child, layers);
}

static NSArray<CALayer *> *VideoRenderers(UIView *player) {
    NSMutableArray<CALayer *> *layers = [NSMutableArray array];
    for (UIView *container in player.subviews) CollectRenderers(container, layers);
    return layers;
}

static void UpdateRenderers(YTMirrorState *state, NSArray<CALayer *> *renderers) {
    for (CALayer *layer in state.transforms.keyEnumerator.allObjects) {
        if ([renderers containsObject:layer]) continue;
        YTMirrorTransform *transform = [state.transforms objectForKey:layer];
        if (CATransform3DEqualToTransform(layer.transform, transform.applied)) {
            SetSurfaceTransform(layer, transform.original);
        }
        [state.transforms removeObjectForKey:layer];
    }

    for (CALayer *layer in renderers) {
        CATransform3D current = layer.transform;
        YTMirrorTransform *transform = [state.transforms objectForKey:layer];
        if (!transform) {
            transform = [YTMirrorTransform new];
            transform.original = current;
            [state.transforms setObject:transform forKey:layer];
        } else if (!CATransform3DEqualToTransform(current, transform.applied)) {
            transform.original = current;
        }

        CATransform3D reflection = CATransform3DMakeScale(-1, 1, 1);
        reflection.m41 = (1 - 2 * layer.anchorPoint.x) * CGRectGetWidth(layer.bounds);
        transform.applied = CATransform3DConcat(reflection, transform.original);
        if (!CATransform3DEqualToTransform(current, transform.applied)) {
            SetSurfaceTransform(layer, transform.applied);
        }
    }
}

static UIView *FindPlayer(UIView *view) {
    for (UIView *ancestor = view.superview; ancestor; ancestor = ancestor.superview) {
        if ([ancestor isKindOfClass:PlayerClass]) return ancestor;
    }
    return nil;
}

@interface YTMirrorSession : NSObject
@property (nonatomic, copy) NSString *videoID;
@property BOOL enabled;
@property BOOL live;
@end
@implementation YTMirrorSession
@end

@interface YTMirrorBinding : NSObject
@property (nonatomic, weak) UIView *player;
@property (nonatomic, weak) UIViewController *controller;
@property (nonatomic, weak) UIViewController *shortsRoot;
@end
@implementation YTMirrorBinding
@end

static char SessionKey, LiveVideoKey, PlayerViewKey, ContextKey;
static char PreviewHostsKey, PreviewBindingKey, PreviewStateKey, FloatingParentKey;
static Class FloatingPlayerClass;
static Class PlayerControllerClass, ShortsContainerClass;

static Method TypedGetter(id object, SEL selector, char expected) {
    Method method = object ? class_getInstanceMethod(object_getClass(object), selector) : NULL;
    if (!method || method_getNumberOfArguments(method) != 2) return NULL;
    char type[16];
    method_getReturnType(method, type, sizeof(type));
    return (type[0] == expected || (expected == 'B' && type[0] == 'c')) ? method : NULL;
}

static id Get(id object, NSString *name) {
    SEL selector = NSSelectorFromString(name);
    if (!TypedGetter(object, selector, '@')) return nil;
    @try { return ((id (*)(id, SEL))objc_msgSend)(object, selector); }
    @catch (__unused NSException *error) { return nil; }
}

static BOOL Yes(id object, NSString *name) {
    SEL selector = NSSelectorFromString(name);
    if (!TypedGetter(object, selector, 'B')) return NO;
    @try { return ((BOOL (*)(id, SEL))objc_msgSend)(object, selector); }
    @catch (__unused NSException *error) { return NO; }
}

static NSString *VideoID(id value) {
    return [value isKindOfClass:NSString.class] && [value length] ? value : nil;
}

static NSString *const RememberedVideosKey = @"YTMirror.Preference.RememberedVideoIDs";

static NSMutableSet<NSString *> *RememberedVideos(void) {
    static NSMutableSet<NSString *> *videos;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        videos = [NSMutableSet set];
        for (id value in [NSUserDefaults.standardUserDefaults arrayForKey:RememberedVideosKey]) {
            NSString *identifier = VideoID(value);
            if (identifier) [videos addObject:identifier];
        }
    });
    return videos;
}

static BOOL IsVideoRemembered(NSString *identifier) {
    return identifier && [RememberedVideos() containsObject:identifier];
}

#include "MemoryStore.inc"

static NSString *CurrentVideo(UIViewController *controller) {
    return VideoID(Get(controller, @"currentVideoID")) ?:
           VideoID(Get(controller, @"contentVideoID"));
}

static BOOL IsShortsRoot(UIViewController *controller) {
    return [NSStringFromClass(controller.class) containsString:@"ReelWatchRootViewController"] ||
        TypedGetter(controller, NSSelectorFromString(@"activeReelPlaybackVideoID"), '@') != NULL;
}

static UIViewController *ShortsRoot(UIViewController *controller) {
    for (UIViewController *parent = controller; parent; parent = parent.parentViewController) {
        if (IsShortsRoot(parent)) return parent;
    }
    return nil;
}

static UIViewController *ShortsRootForView(UIView *view) {
    for (UIResponder *item = view; item; item = item.nextResponder) {
        if (![item isKindOfClass:UIViewController.class]) continue;
        UIViewController *root = ShortsRoot((UIViewController *)item);
        if (root) return root;
    }
    return nil;
}

static UIViewController *ControllerForPlayer(UIView *player) {
    id delegate = Get(player, @"playerViewDelegate");
    if ([delegate isKindOfClass:PlayerControllerClass]) return delegate;
    for (UIResponder *item = player; item; item = item.nextResponder) {
        if ([item isKindOfClass:PlayerControllerClass]) return (UIViewController *)item;
    }
    YTMirrorBinding *context = objc_getAssociatedObject(player, &ContextKey);
    return context.controller;
}

static void BindPlayback(UIView *player, UIViewController *controller, UIViewController *root) {
    if (!player || !controller) return;
    YTMirrorBinding *context = objc_getAssociatedObject(player, &ContextKey);
    if (!context) {
        context = [YTMirrorBinding new];
        objc_setAssociatedObject(player, &ContextKey, context, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    context.controller = controller;
    if (root) context.shortsRoot = root;
}

static BOOL LivePayload(id payload, NSString *videoID) {
    if (!payload) return NO;
    id response = Get(payload, @"playerResponse") ?: payload;
    id details = Get(response, @"videoDetails");
    NSString *reported = VideoID(Get(details, @"videoId")) ?: VideoID(Get(details, @"videoID"));
    if (reported && ![reported isEqualToString:videoID]) return NO;
    return Yes(payload, @"isLivePlayback") || Yes(response, @"isLivePlayback") ||
           Yes(Get(response, @"streamingData"), @"isLivePlayback") || Yes(details, @"isLive");
}

static UIView *FindPlayerBelow(UIView *view) {
    if ([view isKindOfClass:PlayerClass]) return view;
    for (UIView *child in view.subviews.reverseObjectEnumerator) {
        UIView *player = FindPlayerBelow(child);
        if (player) return player;
    }
    return nil;
}

static UIView *ControllerPlayer(UIViewController *controller) {
    YTMirrorBinding *reference = objc_getAssociatedObject(controller, &PlayerViewKey);
    UIView *current = FindPlayerBelow(controller.viewIfLoaded);
    return current ?: reference.player;
}

static UIViewController *PlaybackShortsRoot(UIView *player, UIViewController *controller) {
    YTMirrorBinding *context = objc_getAssociatedObject(player, &ContextKey);
    return ShortsRoot(controller) ?: ShortsRootForView(player) ?: context.shortsRoot;
}

static NSString *SessionVideo(UIViewController *controller, UIViewController *root) {
    NSString *current = CurrentVideo(controller);
    NSString *activeShort = VideoID(Get(root, @"activeReelPlaybackVideoID"));
    // A loaded item can get layout callbacks before it becomes the active Short.
    if (activeShort && current && ![activeShort isEqualToString:current]) return nil;
    return activeShort ?: current;
}

static YTMirrorSession *ResolveSession(UIView *player, UIViewController *controller) {
    if (!controller) return nil;
    UIViewController *root = PlaybackShortsRoot(player, controller);
    NSString *identifier = SessionVideo(controller, root);
    if (!identifier) return nil;

    UIViewController *owner = root ?: controller;
    YTMirrorSession *state = objc_getAssociatedObject(owner, &SessionKey);
    if (![state.videoID isEqualToString:identifier]) {
        state = [YTMirrorSession new];
        state.videoID = identifier;
        state.enabled = IsVideoRemembered(identifier);
        objc_setAssociatedObject(owner, &SessionKey, state, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }

    id video = Get(controller, @"activeVideo");
    if (Yes(controller, @"isLivePlayback") || Yes(video, @"isLive") || Yes(video, @"isPeggedToLive") ||
        [objc_getAssociatedObject(controller, &LiveVideoKey) isEqual:identifier] ||
        LivePayload(Get(controller, @"contentPlayerResponse"), identifier) ||
        LivePayload(Get(controller, @"playerResponse"), identifier)) {
        state.live = YES;
        state.enabled = NO;
    }
    return state;
}

static void UpdatePreview(UIView *host, YTMirrorSession *session) {
    YTMirrorState *rendering = objc_getAssociatedObject(host, &PreviewStateKey);
    if (!session.enabled || session.live || !host.window) {
        if (rendering) {
            UpdateRenderers(rendering, @[]);
            objc_setAssociatedObject(host, &PreviewStateKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        }
        return;
    }

    NSMutableArray<CALayer *> *pictures = [NSMutableArray array];
    for (UIView *child in host.subviews) {
        if ([child isKindOfClass:UIImageView.class] && !CGRectIsEmpty(child.bounds)) {
            [pictures addObject:child.layer];
        }
    }
    if (!rendering && pictures.count) {
        rendering = [YTMirrorState new];
        rendering.transforms = [NSMapTable weakToStrongObjectsMapTable];
        objc_setAssociatedObject(host, &PreviewStateKey, rendering, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    if (rendering) UpdateRenderers(rendering, pictures);
}

static void UpdatePlayerPreviews(UIView *player, YTMirrorSession *session) {
    NSHashTable<UIView *> *hosts = objc_getAssociatedObject(player, &PreviewHostsKey);
    for (UIView *host in hosts) UpdatePreview(host, session);
}

// Playback state no longer depends on a player overlay button.
static void MirrorMenuLogEvent(NSString *line);
static char PlaybackLogKey;
static YTMirrorSession *RefreshPlayer(UIView *player, NSArray<CALayer *> *knownRenderers) {
    if (!player) return nil;
    UIViewController *controller = ControllerForPlayer(player);
    YTMirrorSession *session = ResolveSession(player, controller);
    YTMirrorState *rendering = objc_getAssociatedObject(player, &StateKey);
    if (controller) {
        BindPlayback(player, controller, ShortsRoot(controller));
        YTMirrorBinding *reference = objc_getAssociatedObject(controller, &PlayerViewKey);
        if (!reference) {
            reference = [YTMirrorBinding new];
            objc_setAssociatedObject(controller, &PlayerViewKey, reference, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        }
        reference.player = player;
    }
    if (session.enabled && !session.live && !rendering) {
        rendering = [YTMirrorState new];
        rendering.transforms = [NSMapTable weakToStrongObjectsMapTable];
        objc_setAssociatedObject(player, &StateKey, rendering, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    NSUInteger appliedCount=0;
    if (rendering) {
        NSArray<CALayer *> *renderers = session.enabled && !session.live
            ? (knownRenderers ?: VideoRenderers(player)) : @[];
        UpdateRenderers(rendering, renderers);appliedCount=renderers.count;
    }
    UpdatePlayerPreviews(player, session);
    if(session && player.window && objc_getAssociatedObject(player,&PlaybackLogKey)!=session){
        objc_setAssociatedObject(player,&PlaybackLogKey,session,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        MirrorMenuLogEvent([NSString stringWithFormat:@"PLAYBACK shorts=%d remembered=%d enabled=%d live=%d renderers=%lu",
            PlaybackShortsRoot(player,controller)!=nil,IsVideoRemembered(session.videoID),session.enabled,session.live,(unsigned long)appliedCount]);
    }
    return session;
}

static void RefreshBoundPlayer(UIView *player) {
    if (player && player.window) RefreshPlayer(player, nil);
}

static void InstallHook(Class cls, SEL selector, Method method, IMP hook) {
    if (!class_addMethod(cls, selector, hook, method_getTypeEncoding(method))) {
        class_replaceMethod(cls, selector, hook, method_getTypeEncoding(method));
    }
}

static void InstallViewCallback(Class cls, SEL selector, void (^callback)(UIView *)) {
    Method method = class_getInstanceMethod(cls, selector);
    if (!method) return;
    IMP original = method_getImplementation(method);
    IMP hook = imp_implementationWithBlock(^(UIView *view) {
        ((void (*)(id, SEL))original)(view, selector);
        callback(view);
    });
    InstallHook(cls, selector, method, hook);
}

static UIViewController *PlayerChild(UIViewController *controller) {
    if ([controller isKindOfClass:PlayerControllerClass]) return controller;
    for (UIViewController *child in controller.childViewControllers) {
        UIViewController *result = PlayerChild(child);
        if (result) return result;
    }
    return nil;
}

static UIView *ShortsAncestor(UIView *view) {
    for (; view; view = view.superview) {
        if ([view isKindOfClass:ShortsContainerClass]) return view;
    }
    return nil;
}

static void RefreshPreviewHost(UIView *host) {
    YTMirrorBinding *binding = objc_getAssociatedObject(host, &PreviewBindingKey);
    UIView *player = host.window ? FindPlayer(host) : nil;
    if (host.window && !player) {
        UIView *container = ShortsAncestor(host);
        player = FindPlayerBelow(container);
        if (player.window != host.window) player = nil;
    }

    if (binding.player != player) {
        NSHashTable<UIView *> *previous = objc_getAssociatedObject(binding.player, &PreviewHostsKey);
        [previous removeObject:host];
        UpdatePreview(host, nil);
        if (!binding) {
            binding = [YTMirrorBinding new];
            objc_setAssociatedObject(host, &PreviewBindingKey, binding, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        }
        binding.player = player;
        if (player) {
            NSHashTable<UIView *> *hosts = objc_getAssociatedObject(player, &PreviewHostsKey);
            if (!hosts) {
                hosts = [NSHashTable weakObjectsHashTable];
                objc_setAssociatedObject(player, &PreviewHostsKey, hosts, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
            }
            [hosts addObject:host];
        }
    }

    UIViewController *controller = ControllerForPlayer(player);
    UIViewController *root = controller ? PlaybackShortsRoot(player, controller) : nil;
    YTMirrorSession *session = objc_getAssociatedObject(root ?: controller, &SessionKey);
    NSString *identifier = SessionVideo(controller, root);
    UpdatePreview(host, [session.videoID isEqualToString:identifier] ? session : nil);
}

static void RefreshShortsPlayback(UIView *source, UIViewController *item) {
    if (!source.window) return;
    UIView *base=ShortsAncestor(source) ?: source;
    UIViewController *root=ShortsRoot(item) ?: ShortsRootForView(base);
    NSString *active=VideoID(Get(root,@"activeReelPlaybackVideoID"));
    NSMutableArray<UIView *> *queue=[NSMutableArray arrayWithObject:base];
    NSUInteger visited=0;
    while(queue.count && visited++<900) {
        UIView *view=queue.lastObject; [queue removeLastObject];
        if(view.window!=source.window || view.hidden || view.alpha<.01) continue;
        if([view isKindOfClass:PlayerClass]) {
            UIViewController *controller=ControllerForPlayer(view) ?: PlayerChild(item);
            UIViewController *owner=root ?: ShortsRoot(controller) ?: ShortsRootForView(view);
            NSString *identifier=VideoID(Get(owner,@"activeReelPlaybackVideoID")) ?: active;
            if(controller && owner && (!identifier || [CurrentVideo(controller) isEqualToString:identifier])) {
                BindPlayback(view,controller,owner);
                RefreshPlayer(view,nil);
            }
            continue;
        }
        for(UIView *child in view.subviews) if(queue.count<900)[queue addObject:child];
    }
}
static BOOL IsObjectArgument(Method method, unsigned index) {
    char type[16];
    method_getArgumentType(method, index, type, sizeof(type));
    return type[0] == '@';
}

static void InstallActivation(void) {
    SEL selector = NSSelectorFromString(@"playbackController:didActivateVideo:withPlaybackData:");
    Method method = class_getInstanceMethod(PlayerControllerClass, selector);
    if (!method || method_getNumberOfArguments(method) != 5 ||
        !IsObjectArgument(method, 2) || !IsObjectArgument(method, 3) || !IsObjectArgument(method, 4)) return;
    IMP original = method_getImplementation(method);
    IMP hook = imp_implementationWithBlock(^(UIViewController *controller, id playback, id video, id data) {
        ((void (*)(id, SEL, id, id, id))original)(controller, selector, playback, video, data);
        if (!NSThread.isMainThread) return;
        NSString *identifier = VideoID(Get(video, @"videoID")) ?: CurrentVideo(controller);
        MirrorCaptureResponse(controller, Get(data, @"playerResponse") ?: data, identifier);
        MirrorCaptureResponse(controller, video, identifier);
        if (identifier && (Yes(video, @"isLive") || Yes(video, @"isPeggedToLive") ||
                           LivePayload(data, identifier))) {
            objc_setAssociatedObject(controller, &LiveVideoKey, identifier, OBJC_ASSOCIATION_COPY_NONATOMIC);
        }
        RefreshBoundPlayer(ControllerPlayer(controller));
    });
    InstallHook(PlayerControllerClass, selector, method, hook);
}

static void InstallPlayerResponse(Class cls) {
    SEL selector = NSSelectorFromString(@"setPlayerResponse:CPN:");
    Method method = cls ? class_getInstanceMethod(cls, selector) : NULL;
    if (!method || method_getNumberOfArguments(method) != 4 ||
        !IsObjectArgument(method, 2) || !IsObjectArgument(method, 3)) return;
    IMP original = method_getImplementation(method);
    IMP hook = imp_implementationWithBlock(^(UIViewController *overlay, id response, id cpn) {
        ((void (*)(id, SEL, id, id))original)(overlay, selector, response, cpn);
        if (!NSThread.isMainThread) return;
        UIView *player = FindPlayer(overlay.viewIfLoaded);
        UIViewController *controller = ControllerForPlayer(player);
        id details = Get(Get(response, @"playerResponse") ?: response, @"videoDetails");
        NSString *identifier = VideoID(Get(details, @"videoId")) ?: VideoID(Get(details, @"videoID"));
        MirrorCaptureResponse(controller, Get(response, @"playerResponse") ?: response, identifier);
        if (identifier && LivePayload(response, identifier)) {
            objc_setAssociatedObject(controller, &LiveVideoKey, identifier, OBJC_ASSOCIATION_COPY_NONATOMIC);
        }
        RefreshBoundPlayer(player);
    });
    InstallHook(cls, selector, method, hook);
}

static void InstallFloatingUnload(void) {
    if (!FloatingPlayerClass) return;
    SEL selector = @selector(didMoveToParentViewController:);
    Method method = class_getInstanceMethod(PlayerControllerClass, selector);
    if (!method || method_getNumberOfArguments(method) != 3 || !IsObjectArgument(method, 2)) return;
    IMP original = method_getImplementation(method);
    IMP hook = imp_implementationWithBlock(^(UIViewController *controller, UIViewController *parent) {
        ((void (*)(id, SEL, id))original)(controller, selector, parent);
        if (parent) {
            BOOL floating = [parent isKindOfClass:FloatingPlayerClass];
            objc_setAssociatedObject(controller, &FloatingParentKey, floating ? @YES : nil,
                                     OBJC_ASSOCIATION_RETAIN_NONATOMIC);
            return;
        }
        if (!objc_getAssociatedObject(controller, &FloatingParentKey) ||
            controller.parentViewController || controller.viewIfLoaded.window ||
            CurrentVideo(controller)) return;

        // The close path detaches the floating player and unloads its video before reuse.
        objc_setAssociatedObject(controller, &FloatingParentKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        objc_setAssociatedObject(controller, &SessionKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        objc_setAssociatedObject(controller, &LiveVideoKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        UIView *player = ControllerPlayer(controller);
        if (!player.window) {
            UpdateRenderers(objc_getAssociatedObject(player, &StateKey), @[]);
            UpdatePlayerPreviews(player, nil);
        }
    });
    InstallHook(PlayerControllerClass, selector, method, hook);
}

static void InstallSessionRemoval(Class cls) {
    SEL selector = @selector(didMoveToParentViewController:);
    Method method = cls ? class_getInstanceMethod(cls, selector) : NULL;
    if (!method || method_getNumberOfArguments(method) != 3 || !IsObjectArgument(method, 2)) return;
    IMP original = method_getImplementation(method);
    IMP hook = imp_implementationWithBlock(^(UIViewController *controller, UIViewController *parent) {
        ((void (*)(id, SEL, id))original)(controller, selector, parent);
        if (parent || !objc_getAssociatedObject(controller, &SessionKey)) return;
        // Normal playback can reparent through nil while entering the floating player.
        __weak UIViewController *weakController = controller;
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.75 * NSEC_PER_SEC)),
                       dispatch_get_main_queue(), ^{
            UIViewController *removed = weakController;
            if (!removed || removed.parentViewController || removed.presentingViewController ||
                removed.viewIfLoaded.window) return;
            objc_setAssociatedObject(removed, &SessionKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
            objc_setAssociatedObject(removed, &LiveVideoKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
            UIView *player = ControllerPlayer(removed);
            if (![player window]) UpdateRenderers(objc_getAssociatedObject(player, &StateKey), @[]);
        });
    });
    InstallHook(cls, selector, method, hook);
}


static void InstallAppearance(Class cls, void (^refresh)(UIViewController *)) {
    SEL selector = @selector(viewDidAppear:);
    Method method = cls ? class_getInstanceMethod(cls, selector) : NULL;
    if (!method || method_getNumberOfArguments(method) != 3) return;
    IMP original = method_getImplementation(method);
    IMP hook = imp_implementationWithBlock(^(UIViewController *controller, BOOL animated) {
        ((void (*)(id, SEL, BOOL))original)(controller, selector, animated);
        refresh(controller);
        // The player can be attached after the first appearance callback.
        __weak UIViewController *weakController = controller;
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.18 * NSEC_PER_SEC)),
                       dispatch_get_main_queue(), ^{
            UIViewController *visible = weakController;
            if (visible.viewIfLoaded.window) refresh(visible);
        });
    });
    InstallHook(cls, selector, method, hook);
}

static void InstallShortsExit(Class cls) {
    SEL selector = @selector(viewDidDisappear:);
    Method method = cls ? class_getInstanceMethod(cls, selector) : NULL;
    if (!method || method_getNumberOfArguments(method) != 3) return;
    IMP original = method_getImplementation(method);
    IMP hook = imp_implementationWithBlock(^(UIViewController *controller, BOOL animated) {
        BOOL exits = controller.isMovingFromParentViewController || controller.isBeingDismissed;
        ((void (*)(id, SEL, BOOL))original)(controller, selector, animated);
        if (exits) objc_setAssociatedObject(controller, &SessionKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    });
    InstallHook(cls, selector, method, hook);
}

#include "NativePlayerMenu.inc"
#include "MemorySettings.inc"

static void MirrorTryInstallSettings(NSUInteger remaining) {
    if (InstallMirrorSettings() || !remaining) return;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(5 * NSEC_PER_SEC)),
                   dispatch_get_main_queue(), ^{ MirrorTryInstallSettings(remaining-1); });
}

__attribute__((constructor))
static void YTMirrorStart(void) {
    if (![NSBundle.mainBundle.executableURL.lastPathComponent isEqualToString:@"YouTube"]) return;

    dispatch_async(dispatch_get_main_queue(), ^{
        // YouTube can load settings classes later than its player classes.
        // Queue the next attempt only if a required hook is still missing.
        MirrorTryInstallSettings(12);

        PlayerClass = NSClassFromString(@"YTPlayerView");
        ControlsClass = NSClassFromString(@"YTMainAppControlsOverlayView");
        FloatingPlayerClass = NSClassFromString(@"YTWatchFloatingMiniplayerViewController");
        PlayerControllerClass = NSClassFromString(@"YTPlayerViewController");
        ShortsContainerClass = NSClassFromString(@"YTReelContainerView");
        if (!PlayerClass || !ControlsClass || !PlayerControllerClass) return;
        MirrorMenuInstall();
        InstallViewCallback(PlayerClass, @selector(layoutSubviews), ^(UIView *player) {
            RefreshBoundPlayer(player);
        });
        InstallActivation();
        InstallFloatingUnload();
        InstallPlayerResponse(NSClassFromString(@"YTMainAppVideoPlayerOverlayViewController"));
        // A floating player can temporarily detach while Shorts covers it.
        // Keep its controller-owned session and restore it on appearance.
        InstallAppearance(PlayerControllerClass, ^(UIViewController *controller) {
            UIView *player = ControllerPlayer(controller);
            BindPlayback(player, controller, ShortsRoot(controller));
            RefreshPlayer(player, nil);
        });
        InstallAppearance(FloatingPlayerClass, ^(UIViewController *mini) {
            UIViewController *controller = PlayerChild(mini);
            UIView *player = ControllerPlayer(controller) ?: FindPlayerBelow(mini.viewIfLoaded);
            BindPlayback(player, controller, nil);
            RefreshPlayer(player, nil);
        });
        InstallViewCallback(PlayerClass, @selector(didMoveToWindow), ^(UIView *player) {
            if (player.window) RefreshBoundPlayer(player);
        });
        InstallAppearance(NSClassFromString(@"YTReelContainerViewController"), ^(UIViewController *item) {
            RefreshShortsPlayback(item.viewIfLoaded, item);
        });
        for (NSString *name in @[@"YTReelContainerViewController", @"YTReelPlaybackViewController",
                                  @"YTReelPlayerViewController", @"YTShortsPlayerViewController",
                                  @"YTReelWatchRootViewController", @"YTAppReelWatchRootViewController"]) {
            Class cls = NSClassFromString(name);
            if (!cls) continue;
            InstallViewCallback(cls, @selector(viewDidLayoutSubviews), ^(UIView *receiver) {
                UIViewController *controller = (UIViewController *)receiver;
                RefreshShortsPlayback(controller.viewIfLoaded, controller);
            });
        }
        Class reelOverlay = NSClassFromString(@"YTReelWatchPlaybackOverlayView");
        if (reelOverlay) {
            InstallViewCallback(reelOverlay, @selector(layoutSubviews), ^(UIView *view) {
                RefreshShortsPlayback(view, nil);
            });
        }
        Class shortsRoot = NSClassFromString(@"YTReelWatchRootViewController") ?:
                           NSClassFromString(@"YTAppReelWatchRootViewController");
        InstallSessionRemoval(shortsRoot);
        InstallShortsExit(shortsRoot);
        if (ShortsContainerClass) {
            InstallViewCallback(ShortsContainerClass, @selector(layoutSubviews), ^(UIView *container) {
                RefreshShortsPlayback(container, nil);
            });
            InstallViewCallback(ShortsContainerClass, @selector(didMoveToWindow), ^(UIView *container) {
                RefreshShortsPlayback(container, nil);
            });
        }
        for (NSString *name in @[@"YTBigBoardOverlayView", @"YTStoryboardFrameView"]) {
            Class cls = NSClassFromString(name);
            if (!cls) continue;
            void (^refresh)(UIView *) = ^(UIView *host) { RefreshPreviewHost(host); };
            InstallViewCallback(cls, @selector(layoutSubviews), refresh);
            InstallViewCallback(cls, @selector(didMoveToWindow), refresh);
            InstallViewCallback(cls, @selector(didMoveToSuperview), refresh);
        }
    });
}
