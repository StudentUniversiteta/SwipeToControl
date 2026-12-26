#include <CoreGraphics/CoreGraphics.h>
#include <dispatch/dispatch.h>
#include <stdatomic.h>
#include <time.h>
#include "bridge.h"
#include "gesture.h"
#include <dlfcn.h>
#include <stddef.h>
#include <stdlib.h>
#include <pthread.h>

// Private MultitouchSupport ABI. Only the contact identity, state and
// normalized position are used. Verify layout on new macOS releases.
typedef struct {
    int frame;
    double time;
    int id,state,finger,hand;
    float x,y;
    unsigned char rest[56];
} Touch;
_Static_assert(sizeof(Touch)==96 && offsetof(Touch,x)==32,"Touch layout");
typedef int (*Callback)(void *,Touch *,int,double,int);
static void (*fire)(int);
static int activeEdge;
static atomic_int edges = Right;
void setEdges(int value) { atomic_store(&edges, value); }

// All scroll state lives on the main run loop. Only phase changes cross
// from the private framework's callback thread.
static CFMachPortRef tap;
static CFMachPortRef pointerTap;
static CGPoint anchor;
static bool anchored, confirmed;

static void rememberPosition(void) {
    CGEventRef snapshot = CGEventCreate(NULL);
    anchored = snapshot != NULL;
    if (snapshot) {
        anchor = CGEventGetLocation(snapshot);
        CFRelease(snapshot);
    }
}

static void restorePosition(void) {
    if (!anchored || !confirmed) return;
    // Avoid a warp (and its effect on subsequent mouse input) when the
    // tap already kept the displayed pointer at the original position.
    CGEventRef now = CGEventCreate(NULL);
    if (!now) return;
    CGPoint position = CGEventGetLocation(now);
    CFRelease(now);
    if (fabs(position.x-anchor.x) >= 1 || fabs(position.y-anchor.y) >= 1)
        CGWarpMouseCursorPosition(anchor);
}
static const int64_t replayTag = 0x5354435265706c79;
static bool guardPointer, reduceJump, edgeLock;
static atomic_int entryDirection;
static CGEventRef deferred;
static unsigned holdSequence;
static CGPoint lastLocation;
static bool hasLocation;

// Only the main run loop owns the taps, buffered events and deadlines.
// The device callback sends ordered phase changes, never mutable state.
typedef struct {
    CGEventRef events[128];
    unsigned count;
} Queue;
static Queue wheel;
static unsigned sequence;

static bool enqueue(Queue *q, CGEventRef e) {
    if (q->count == sizeof(q->events)/sizeof(q->events[0])) return false;
    CGEventRef copy = CGEventCreateCopy(e);
    if (!copy) return false;
    q->events[q->count++] = copy;
    return true;
}

static void flush(Queue *q, bool replay, CGEventTapProxy proxy) {
    for (unsigned i=0; i<q->count; ++i) {
        CGEventRef e = q->events[i];
        if (replay) {
            CGEventSetIntegerValueField(e,kCGEventSourceUserData,replayTag);
            if (proxy) CGEventTapPostEvent(proxy,e);
            else CGEventPost(kCGSessionEventTap,e);
        }
        CFRelease(e);
    }
    q->count = 0;
}

static void watchPointer(bool enabled) {
    guardPointer = enabled;
    // Keep the tap installed during the opt-in mode. Enabling it from the
    // main queue on first contact lets the first mouse event escape.
    bool wanted = enabled || reduceJump;
    if (pointerTap && CGEventTapIsEnabled(pointerTap) != wanted)
        CGEventTapEnable(pointerTap, wanted);
}

static void finishEntry(bool replay) {
    ++holdSequence;
    if (!deferred) return;
    if (replay) {
        CGEventSetIntegerValueField(deferred, kCGEventSourceUserData, replayTag);
        CGEventPost(kCGSessionEventTap, deferred);
        lastLocation = CGEventGetLocation(deferred);
        hasLocation = true;
    }
    CFRelease(deferred);
    deferred = NULL;
}

void setReduceJump(int enabled) {
    reduceJump = enabled != 0;
    if (!reduceJump) { edgeLock = false; finishEntry(true); }
    watchPointer(guardPointer);
}

// A chassis entry starts with a boundary record before the first active
// touch. Pin only after the same contact moves inward. Cancelling a mouse
// event by itself does not guarantee the displayed cursor stayed still.
static void pinEntry(void) {
    if (!reduceJump || !anchored || edgeLock || !atomic_load(&entryDirection)) return;
    edgeLock = true;
    CGWarpMouseCursorPosition(anchor);
    unsigned sequence = ++holdSequence;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 100*NSEC_PER_MSEC),
                   dispatch_get_main_queue(), ^{
        if (sequence == holdSequence && edgeLock && !guardPointer) {
            edgeLock = false;
            atomic_store(&entryDirection,0);
            finishEntry(true);
        }
    });
}

static CGEventRef pointer(CGEventTapProxy proxy, CGEventType type, CGEventRef e, void *context) {
    if (type == kCGEventTapDisabledByTimeout || type == kCGEventTapDisabledByUserInput) {
        // Our own disable request also generates a notification. Never
        // echo it to WindowServer or act on a stale notification.
        if (!(guardPointer || reduceJump) || !pointerTap || CGEventTapIsEnabled(pointerTap))
            return e;
        edgeLock = false;
        finishEntry(true);
        CGEventTapEnable(pointerTap, true);
        return e;
    }
    if (type != kCGEventMouseMoved) {
        edgeLock = false;
        // A click is authoritative. Never replay an older position over it.
        atomic_store(&entryDirection,0);
        finishEntry(false);
        hasLocation = false;
        return e;
    }
    if (CGEventGetIntegerValueField(e,kCGEventSourceUserData)==replayTag) return e;
    CGPoint point = CGEventGetLocation(e);
    if (edgeLock && anchored && !CGPointEqualToPoint(point,anchor)) {
        CGWarpMouseCursorPosition(anchor);
    }
    if (guardPointer) {
        if (!edgeLock && !CGPointEqualToPoint(point, anchor)) restorePosition();
        return NULL;
    }
    if (!reduceJump) return e;
    int direction = atomic_load(&entryDirection);
    if (!direction && !deferred) { lastLocation = point; hasLocation = true; return e; }
    if (direction) {
        double dx = CGEventGetIntegerValueField(e,kCGMouseEventDeltaX)*direction;
        double dy = fabs(CGEventGetIntegerValueField(e,kCGMouseEventDeltaY)*1.0);
        if (!edgeLock && !deferred && fabs(dx) <= 1 && dy <= 1) return e;
        // An ordinary slow, vertical or outward start passes through immediately.
        if (edgeLock || (dx > dy && (deferred || dx >= 3))) {
            CGEventRef copy = CGEventCreateCopy(e);
            if (copy) {
                if (!deferred) {
                    unsigned token = ++holdSequence;
                    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (edgeLock ? 100 : 65)*NSEC_PER_MSEC),
                                   dispatch_get_main_queue(), ^{
                        if (token == holdSequence && !guardPointer) {
                            edgeLock = false;
                            atomic_store(&entryDirection,0);
                            finishEntry(true);
                        }
                    });
                } else CFRelease(deferred);
                deferred = copy;
                return NULL;
            }
        }
        atomic_store(&entryDirection,0);
    }
    // The current absolute location supersedes any pending movement.
    finishEntry(false);
    lastLocation = point;
    hasLocation = true;
    return e;
}
static Filter filter;
static bool tracking;
static bool ended;
static bool scrollEnabled, lifted;
static unsigned scrollSession;
static uint64_t lastMomentum;

static void watchScroll(bool enabled) {
    if (enabled == scrollEnabled) return;
    scrollEnabled = enabled;
    ++scrollSession;
    if (tap) CGEventTapEnable(tap, enabled);
}

static void stopScroll(void) {
    watchScroll(false);
    filter = (Filter){0};
    lifted = false;
    lastMomentum = 0;
}

// A lift can precede the final scroll and first momentum event. One timer
// per gesture handles missing end events without polling between gestures.
static void expireScroll(unsigned session) {
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 150*NSEC_PER_MSEC),
                   dispatch_get_main_queue(), ^{
        if (session != scrollSession || !scrollEnabled) return;
        if (lastMomentum && clock_gettime_nsec_np(CLOCK_UPTIME_RAW)-lastMomentum < 150*NSEC_PER_MSEC)
            expireScroll(session);
        else stopScroll();
    });
}
static void drain(bool replay) {
    tracking = false;
    flush(&wheel,replay,NULL);
}

static void releasePointer(void) {
    ++sequence;
    edgeLock = false;
    if (guardPointer) watchPointer(false);
    finishEntry(!confirmed);
    restorePosition();
    confirmed = anchored = false;
}

void flushScroll(void) { releasePointer(); stopScroll(); drain(true); }

static void transition(Phase phase) {
    if (phase == Waiting) ++sequence;
    if (phase == Waiting || (phase == Tracking && !anchored)) rememberPosition();
    if (phase == Waiting && deferred && hasLocation) {
        anchor = lastLocation;
        anchored = true;
    }
    if (phase == Idle || phase == Rejected) releasePointer();
    if (phase == Idle) {
        if (scrollEnabled && filter.momentum) {
            lifted = true;
            expireScroll(scrollSession);
        } else stopScroll();
        drain(true);
        return;
    }
    if (phase == Matched) {
        if (!tracking) return; // Already passed this sequence through.
        finishEntry(false);
        confirmed = true;
        lastLocation = anchor;
        hasLocation = anchored;
        restorePosition();
        drain(false);
        filter.direct = !ended;
        filter.momentum = true;
        fire(activeEdge);
        return;
    }
    if (phase == Waiting || phase == Rejected || phase == Tracking) {
        stopScroll();
        drain(true);
    }
    if (phase == Tracking) {
        watchScroll(true);
        // Correct any displacement already applied by WindowServer before
        // our tap. Never warp on a speculative single-finger contact.
        if (deferred && anchored) {
            CGEventRef now = CGEventCreate(NULL);
            if (now && !CGPointEqualToPoint(CGEventGetLocation(now),anchor))
                CGWarpMouseCursorPosition(anchor);
            if (now) CFRelease(now);
        }
        tracking = true;
        ended = false;
        unsigned token = ++sequence;
        watchPointer(true);
        // Fail open if the device stops delivering frames mid-swipe.
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 1500*NSEC_PER_MSEC),
                       dispatch_get_main_queue(), ^{
            if (token == sequence && guardPointer) {
                releasePointer();
                stopScroll();
                drain(true);
            }
        });
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 560*NSEC_PER_MSEC),
                       dispatch_get_main_queue(), ^{
            if (tracking && token == sequence) transition(Rejected);
        });
    }
}

static void cancelScroll(CGEventTapProxy proxy) {
    releasePointer();
    stopScroll();
    tracking = false;
    flush(&wheel,true,proxy);
}

static CGEventRef scroll(CGEventTapProxy proxy, CGEventType type, CGEventRef e, void *context) {
    if (type != kCGEventScrollWheel) {
        if (!scrollEnabled || (tap && CGEventTapIsEnabled(tap))) return e;
        scrollEnabled = false;
        ++scrollSession;
        cancelScroll(NULL);
        return e;
    }
    if (!scrollEnabled) return e;
    if (CGEventGetIntegerValueField(e,kCGEventSourceUserData) == replayTag) return e;
    if (!CGEventGetIntegerValueField(e,kCGScrollWheelEventIsContinuous)) return e;
    int p = CGEventGetIntegerValueField(e,kCGScrollWheelEventScrollPhase);
    int m = CGEventGetIntegerValueField(e,kCGScrollWheelEventMomentumPhase);
    if (!p && !m) return e;
    bool begin = p & (kCGScrollPhaseBegan | kCGScrollPhaseMayBegin);
    bool end = p & (kCGScrollPhaseEnded | kCGScrollPhaseCancelled);
    if (lifted && begin && !m) {
        stopScroll();
        return e;
    }
    if (consume(&filter, begin, end, m != 0, m == kCGMomentumScrollPhaseEnd)) {
        if (m == kCGMomentumScrollPhaseEnd || (p & kCGScrollPhaseCancelled)) stopScroll();
        else if (m) lastMomentum = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
        return NULL;
    }
    if (!tracking || (m && !ended)) return e;
    // A second start after an end belongs to another gesture. Never
    // absorb that start into the previous candidate.
    if ((ended && begin && !m) || (p & kCGScrollPhaseCancelled)) {
        cancelScroll(proxy);
        return e;
    }
    if (end) ended = true;
    if (enqueue(&wheel,e)) return NULL;
    cancelScroll(proxy);
    return e;
}

static int receive(void *device, Touch *data, int count, double t, int frame) {
    static Gesture gesture;
    static int direction;
    static double boundaryTime;
    static float boundaryX, boundaryY;
    static bool pinned;
    static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
    Contact p[2]={{0}};
    int n=0;
    for (int i=0;i<count;i++) {
        Touch s=data[i];
        if (s.state!=3 && s.state!=4) continue;
        if (n==2) { n++; break; }
        p[n++]=(Contact){s.id,s.x,s.y};
    }
    pthread_mutex_lock(&lock);
    if (count == 0) { direction = 0; pinned = false; }
    if (count == 1 && data[0].state == 1 && gesture.phase == Idle) {
        boundaryX = data[0].x;
        boundaryTime = t;
        boundaryY = data[0].y;
        direction = boundaryX >= .995f ? -1 : boundaryX <= .005f ? 1 : 0;
        pinned = false;
    }
    Phase old = gesture.phase;
    Phase next = swipe(&gesture, atomic_load(&edges), t, n, p[0], p[1]);
    if (next == Waiting && direction && !pinned && fabsf(p[0].y-boundaryY) < .06f &&
        fabsf(p[0].x-boundaryX) < .15f &&
        t >= boundaryTime && t-boundaryTime < .040 &&
        direction*(p[0].x-boundaryX) >= .005f) {
        pinned = true;
    } else if (next == Rejected || next == Matched || (next == Idle && old != Idle)) {
        direction = 0;
        pinned = false;
    }
    if (old != next && !(next == Idle && old == Rejected)) {
        int side = gesture.direction == 1 ? Left : Right;
        // Publish immediately on the touch callback thread, before AppKit runs.
        if (next == Waiting) atomic_store(&entryDirection, gesture.a.x > .5f ? -1 : 1);
        else if (next != Tracking) atomic_store(&entryDirection,0);
        dispatch_async(dispatch_get_main_queue(), ^{
            if (next == Tracking) {
                atomic_store(&entryDirection,0);
                activeEdge = side;
            }
            transition(next);
        });
    }
    if (next == Waiting && pinned && direction) {
        direction = 0;
        dispatch_async(dispatch_get_main_queue(), ^{ pinEntry(); });
    }
    if (next == Waiting && t-gesture.start >= (pinned ? .100 : .065)) {
        if (atomic_exchange(&entryDirection,0))
            dispatch_async(dispatch_get_main_queue(), ^{ edgeLock = false; finishEntry(true); });
    }
    pthread_mutex_unlock(&lock);
    return 0;
}
int listenForSwipe(void (*action)(int)) {
    void *lib=dlopen("/System/Library/PrivateFrameworks/MultitouchSupport.framework/MultitouchSupport",RTLD_NOW);
    if (!lib) return 1;
    void *(*create)(void)=dlsym(lib,"MTDeviceCreateDefault");
    void (*subscribe)(void *,Callback)=dlsym(lib,"MTRegisterContactFrameCallback");
    int (*start)(void *,int)=dlsym(lib,"MTDeviceStart");
    if (!create || !subscribe || !start) return 2;
    void *dev=create();
    if (!dev) return 3;
    tap = CGEventTapCreate(kCGSessionEventTap, kCGHeadInsertEventTap,
        kCGEventTapOptionDefault, CGEventMaskBit(kCGEventScrollWheel), scroll, NULL);
    if (!tap) return 4;
    CGEventTapEnable(tap, false);
    CFRunLoopSourceRef source = CFMachPortCreateRunLoopSource(NULL, tap, 0);
    CFRunLoopAddSource(CFRunLoopGetMain(), source, kCFRunLoopCommonModes);
    CFRelease(source);
    CGEventMask pointerMask = CGEventMaskBit(kCGEventMouseMoved) |
        CGEventMaskBit(kCGEventLeftMouseDown) | CGEventMaskBit(kCGEventRightMouseDown) |
        CGEventMaskBit(kCGEventOtherMouseDown);
    pointerTap = CGEventTapCreate(kCGHIDEventTap, kCGHeadInsertEventTap,
        kCGEventTapOptionDefault, pointerMask, pointer, NULL);
    if (!pointerTap) pointerTap = CGEventTapCreate(kCGSessionEventTap, kCGHeadInsertEventTap,
        kCGEventTapOptionDefault, pointerMask, pointer, NULL);
    if (pointerTap) {
        watchPointer(false);
        source = CFMachPortCreateRunLoopSource(NULL, pointerTap, 0);
        CFRunLoopAddSource(CFRunLoopGetMain(), source, kCFRunLoopCommonModes);
        CFRelease(source);
    }
    fire=action;
    subscribe(dev,receive);
    int result = start(dev,0);
    if (result) {
        CFMachPortInvalidate(tap);
        CFRelease(tap);
        tap = NULL;
        if (pointerTap) {
            CFMachPortInvalidate(pointerTap);
            CFRelease(pointerTap);
            pointerTap = NULL;
        }
    }
    return result;
}
