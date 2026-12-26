// Exercise real main-queue delivery and timer invalidation without installing
// taps, moving the system pointer or synthesizing global events.
#include <CoreGraphics/CoreGraphics.h>
#include <assert.h>
#include <stdio.h>
static int hits, posts;
static CGError noWarp(CGPoint p) { return kCGErrorSuccess; }
static void noPost(CGEventTapLocation where, CGEventRef event) { ++posts; }
#define CGWarpMouseCursorPosition noWarp
#define CGEventPost noPost
#include "../bridge.c"

static void hit(int side) { assert(side == Right); ++hits; }
static void frame(int count, int state, double t, float x) {
    Touch a[4] = {{.id=1,.state=state,.x=x,.y=.5},
                  {.id=2,.state=4,.x=x-.08f,.y=.5},
                  {.id=3,.state=4,.x=.76,.y=.4},
                  {.id=4,.state=4,.x=.7,.y=.3}};
    receive(NULL,a,count,t,0);
}
static void run(void) {
    for (int i=0;i<100;i++) {
        double t=i*.25;
        frame(1,1,t,1);
        frame(1,3,t+.01,.99);
        frame(2,4,t+.03,.96);
        frame(2,4,t+.05,.88);
        frame(0,0,t+.06,0);
        frame(2,4,t+.08,.55);
        frame(0,0,t+.09,0);
        frame(2,4,t+.10,.98);
        frame(3+i%2,4,t+.11,.97);
        frame(0,0,t+.12,0);
    }
    // Missing lift: the pending candidate must fail open.
    frame(2,4,30,.98);
    dispatch_async(dispatch_get_main_queue(), ^{
        assert(hits==100 && guardPointer && tracking && scrollEnabled);
        assert(!edgeLock && !posts);
    });
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,700*NSEC_PER_MSEC),
                   dispatch_get_main_queue(), ^{
        assert(!guardPointer && !tracking && !scrollEnabled && !anchored);
        frame(0,0,31,0);
        frame(2,4,32,.98);
        frame(2,4,32.04,.88);
    });
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,1800*NSEC_PER_MSEC),
                   dispatch_get_main_queue(), ^{
        // Old safety timers must not release this newer matched gesture.
        assert(hits==101 && guardPointer && scrollEnabled);
    });
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,2500*NSEC_PER_MSEC),
                   dispatch_get_main_queue(), ^{
        assert(!guardPointer && !scrollEnabled && !confirmed && !posts);
        puts("Async sequences and missing contact frames passed");
        exit(0);
    });
}
int main(void) {
    fire=hit;
    setReduceJump(1);
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT,0), ^{ run(); });
    dispatch_main();
}
