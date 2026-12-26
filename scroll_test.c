// Run the real event callback without installing a tap or posting input.
#include <CoreGraphics/CoreGraphics.h>
#include <assert.h>
#include <stdio.h>
static int posts, hits, replays;
static CGPoint replayed;
static void recordPost(CGEventTapLocation location, CGEventRef event) {
    assert(location == kCGSessionEventTap);
    if (CGEventGetType(event)==kCGEventMouseMoved) {
        replayed=CGEventGetLocation(event);
        replays++;
        return;
    }
    assert(CGEventGetIntegerValueField(event, kCGScrollWheelEventPointDeltaAxis2) == ++posts);
}
#define CGEventPost recordPost
static int warps;
static CGPoint target;
static CGError recordWarp(CGPoint point) {
    target = point;
    warps++;
    return kCGErrorSuccess;
}
#define CGWarpMouseCursorPosition recordWarp
static CGPoint simulatedCursor;
static CGEventRef mockSnapshot(CGEventSourceRef source) {
    return CGEventCreateMouseEvent(NULL,kCGEventMouseMoved,simulatedCursor,0);
}
#define CGEventCreate mockSnapshot
static int tapCommands;
static bool tapState;
static void recordTap(CFMachPortRef port, bool enable) {
    assert(port);
    tapCommands++;
    tapState = enable;
}
#define CGEventTapEnable recordTap
#define CGEventTapIsEnabled(port) (tapState)
// Feed synthetic frames synchronously through the production callback.
#define dispatch_async(queue, block) (block)()
#include "bridge.c"
#undef dispatch_async

static int expected = Left;
static void hit(int side) { assert(side == expected); hits++; }
static bool passed(int phase, int momentum, int delta) {
    CGEventRef event = CGEventCreateScrollWheelEvent(NULL,kCGScrollEventUnitPixel,2,0,delta);
    assert(event);
    CGEventSetIntegerValueField(event,kCGScrollWheelEventIsContinuous,1);
    CGEventSetIntegerValueField(event,kCGScrollWheelEventScrollPhase,phase);
    CGEventSetIntegerValueField(event,kCGScrollWheelEventMomentumPhase,momentum);
    bool result = scroll(NULL,kCGEventScrollWheel,event,NULL) == event;
    CFRelease(event);
    return result;
}
int main(void) {
    pointerTap = (CFMachPortRef)&tapState;
    tapState = true;
    watchPointer(false);
    assert(!tapState && tapCommands == 1);
    for (int i=0; i<1000; ++i)
        pointer(NULL,kCGEventTapDisabledByUserInput,NULL,NULL);
    assert(tapCommands == 1);
    watchPointer(true);
    tapState = false;
    pointer(NULL,kCGEventTapDisabledByTimeout,NULL,NULL);
    assert(tapState && tapCommands == 3);
    pointer(NULL,kCGEventTapDisabledByUserInput,NULL,NULL);
    assert(tapCommands == 3);
    watchPointer(false);
    pointerTap = NULL;
    puts("Event tap feedback loop tests passed");
    fire = hit;
    activeEdge = Left;
    CGEventRef move = CGEventCreateMouseEvent(NULL,kCGEventMouseMoved,CGPointZero,kCGMouseButtonLeft);
    assert(move);
    CGEventSetIntegerValueField(move,kCGMouseEventDeltaY,0);
    CGEventSetIntegerValueField(move,kCGMouseEventDeltaX,-3);
    transition(Waiting);
    assert(!scrollEnabled);
    assert(pointer(NULL,kCGEventMouseMoved,move,NULL) == move);
    transition(Tracking);
    assert(scrollEnabled);
    assert(!pointer(NULL,kCGEventMouseMoved,move,NULL));
    assert(pointer(NULL,kCGEventLeftMouseDragged,move,NULL) == move);
    CGEventSetIntegerValueField(move,kCGMouseEventDeltaX,3);
    assert(!pointer(NULL,kCGEventMouseMoved,move,NULL));
    transition(Rejected);
    assert(!warps && !guardPointer);
    assert(passed(1,0,1));
    transition(Tracking);
    assert(passed(0,0,1));
    assert(!passed(1,0,1));
    assert(!passed(2,0,2));
    transition(Rejected);
    assert(!scrollEnabled);
    assert(posts == 2 && !hits && passed(2,0,3));
    transition(Tracking);
    assert(!passed(128,0,1));
    assert(!passed(1,0,2));
    anchored = true;
    anchor = CGPointMake(120,230);
    transition(Matched);
    assert(warps == 1 && CGPointEqualToPoint(target,anchor));
    assert(!pointer(NULL,kCGEventMouseMoved,move,NULL));
    assert(hits == 1 && posts == 2);
    assert(!passed(2,0,3));
    transition(Idle);
    assert(warps == 3 && !guardPointer && !anchored);
    assert(pointer(NULL,kCGEventMouseMoved,move,NULL) == move);
    CFRelease(move);
    assert(!passed(4,0,0));
    assert(!passed(0,1,3));
    assert(!passed(0,2,2));
    assert(!passed(0,3,0));
    assert(!scrollEnabled);
    assert(passed(1,0,1));
    assert(passed(0,1,1));
    activeEdge = expected = Right;
    transition(Tracking);
    anchored = true;
    anchor = CGPointMake(320,140);
    assert(!passed(1,0,1));
    transition(Matched);
    transition(Matched);
    assert(hits == 2 && warps == 4 && CGPointEqualToPoint(target,anchor));
    assert(!passed(4,0,0));
    transition(Idle);
    assert(warps == 5 && !guardPointer);
    // Start a real central two-finger sequence while the previous edge
    // swipe is waiting for momentum. Both directions must bypass the tap.
    assert(scrollEnabled);
    for(int beta=0;beta<2;beta++) for(int mask=1;mask<=3;mask++)
    for (int dir=-1; dir<=1; dir+=2) {
        setReduceJump(beta);
        setEdges(mask);
        Touch center[2]={{.id=1,.state=4,.x=.43,.y=.5},{.id=2,.state=4,.x=.57,.y=.5}};
        for (int i=0;i<32;i++) {
            receive(NULL,center,2,i*.008,i);
            assert(!scrollEnabled && !guardPointer && passed(i ? 2 : 1,0,dir));
            center[0].x+=dir*.012;
            center[1].x+=dir*.012;
        }
        receive(NULL,NULL,0,.26,32);
        assert(!scrollEnabled && passed(4,0,0) && passed(0,1,dir));
    }
    // No forced pointer write if it stayed in place.
    anchored=confirmed=true;
    anchor=simulatedCursor;
    restorePosition();
    assert(warps==5);
    anchored=confirmed=false;
    // Cancelled and rapid sequences must not swallow the next begin.
    transition(Tracking);
    assert(!passed(128,0,3) && !passed(1,0,4) && !passed(2,0,5));
    assert(passed(8,0,0) && posts==5 && !scrollEnabled && !guardPointer);
    transition(Tracking);
    assert(!passed(1,0,6) && !passed(4,0,7));
    assert(passed(128,0,0) && posts==7 && !scrollEnabled);
    transition(Idle);
    setReduceJump(1);
    setEdges(Left | Right);
    move = CGEventCreateMouseEvent(NULL,kCGEventMouseMoved,CGPointMake(150,200),kCGMouseButtonLeft);
    int baseline = warps;
    // Enter from the chassis with separated fingers, without proximity hints.
    for (int enabled=0; enabled<=1; enabled++) {
        setReduceJump(enabled);
        for (int x=75; x<=99; x++) {
            Touch entry[2]={{.id=1,.state=3,.x=x/100.f,.y=.5},{.id=2,.state=3,.x=.98,.y=.5}};
            receive(NULL,entry,1,0,0);
            CGEventSetIntegerValueField(move,kCGMouseEventDeltaX,-15);
            CGEventSetIntegerValueField(move,kCGMouseEventDeltaY,1);
            assert((pointer(NULL,kCGEventMouseMoved,move,NULL)==NULL) == enabled);
            entry[0].x-=.05;
            receive(NULL,entry,2,.045,1);
            assert(guardPointer);
            entry[0].x-=.08;
            entry[1].x-=.08;
            receive(NULL,entry,2,.075,2);
            receive(NULL,NULL,0,.09,3);
            assert(!guardPointer && !deferred && !replays);
        }
    }
    assert(hits==52);
    baseline=warps;
    // A boundary approach alone must not fire a shortcut or leave the pointer locked.
    for (int enabled=0; enabled<2; ++enabled) {
        setReduceJump(enabled);
        Touch edge={.id=9,.state=1,.x=1,.y=.5};
        receive(NULL,&edge,1,0,0);
        edge.id=1; edge.state=3; edge.x=.98;
        receive(NULL,&edge,1,.008,1);
        assert(edgeLock==enabled);
        receive(NULL,&edge,1,.12,2);
        assert(!edgeLock && !guardPointer);
        receive(NULL,NULL,0,.13,3);
        assert(hits==52);
    }
    baseline=warps;
    int count=0;
    for (int start=0;start<=100;start++) {
        for (int dir=-1;dir<=1;dir+=2) {
            Touch finger={.id=1,.state=3,.x=start/100.f,.y=.5};
            int before=replays;
            bool inward=(start>=65 && dir<0)||(start<=35 && dir>0);
            for (int i=0;i<48;i++) {
                receive(NULL,&finger,1,i/120.,i);
                CGEventSetLocation(move,CGPointMake(700+dir*10*i,200));
                CGEventSetIntegerValueField(move,kCGMouseEventDeltaX,dir*10);
                bool suppressed=pointer(NULL,kCGEventMouseMoved,move,NULL)==NULL;
                assert(suppressed==(inward && i<8));
                finger.state=4;
                count++;
            }
            receive(NULL,NULL,0,.41,49);
            assert(!deferred && warps==baseline);
            assert(replays==before+inward);
            if(inward) assert(replayed.x==700+dir*70);
        }
    }
    printf("%d single-finger frames, 50 staggered swipes passed\n",count);
    Touch finger={.id=1,.state=3,.x=.80,.y=.5};
    receive(NULL,&finger,1,0,0);
    CGEventSetIntegerValueField(move,kCGMouseEventDeltaX,-2);
    assert(pointer(NULL,kCGEventMouseMoved,move,NULL)==move);
    receive(NULL,NULL,0,.01,1);
    receive(NULL,&finger,1,0,0);
    CGEventSetIntegerValueField(move,kCGMouseEventDeltaX,-8);
    CGEventSetIntegerValueField(move,kCGMouseEventDeltaY,12);
    assert(pointer(NULL,kCGEventMouseMoved,move,NULL)==move);
    receive(NULL,NULL,0,.01,1);
    receive(NULL,&finger,1,0,0);
    CGEventSetIntegerValueField(move,kCGMouseEventDeltaY,0);
    assert(!pointer(NULL,kCGEventMouseMoved,move,NULL));
    int before=replays;
    assert(pointer(NULL,kCGEventLeftMouseDown,move,NULL)==move);
    assert(!deferred && replays==before);
    receive(NULL,NULL,0,.01,1);
    receive(NULL,&finger,1,0,0);
    CGEventSetIntegerValueField(move,kCGMouseEventDeltaX,0);
    assert(pointer(NULL,kCGEventMouseMoved,move,NULL)==move);
    CGEventSetIntegerValueField(move,kCGMouseEventDeltaX,-12);
    assert(!pointer(NULL,kCGEventMouseMoved,move,NULL));
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,100*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
        assert(!deferred && replays==before+1);
        transition(Tracking);
        transition(Matched);
        transition(Idle);
        assert(scrollEnabled && !passed(0,1,2));
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,350*NSEC_PER_MSEC),
                       dispatch_get_main_queue(), ^{
            assert(!scrollEnabled && passed(1,0,1));
            puts("Pointer, central swipe, scroll and momentum timeout tests passed");
            exit(0);
        });
    });
    CFRelease(move);
    dispatch_main();
}
