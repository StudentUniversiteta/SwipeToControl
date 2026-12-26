#import <Cocoa/Cocoa.h>
#include <dlfcn.h>
#include <stdatomic.h>
#include <pthread.h>
#include <time.h>
#include <sys/stat.h>
typedef struct {
    int frame;
    double time;
    int id,state,finger,hand;
    float x,y;
    unsigned char rest[56];
} Touch;
_Static_assert(sizeof(Touch)==96 && offsetof(Touch,x)==32,"Touch layout");
typedef int (*Callback)(void *,Touch *,int,double,int);
static FILE *out;
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static uint64_t startTime, tail;
static CGPoint origin, last;
static bool ready;
static uint64_t now(void){return clock_gettime_nsec_np(CLOCK_UPTIME_RAW);}
static void sample(Touch *data,int count) {
    pthread_mutex_lock(&lock);
    uint64_t t=now();
    if (!ready) goto done;
    @autoreleasepool {
        NSPoint p=NSEvent.mouseLocation;
        if (count>0 && t>=tail) {
            if (data[0].x < .60) { last=p; goto done; }
            origin=last;
        }
        if (count>0) tail=t+120000000;
        if(t<tail){
            fprintf(out,"%.2f,%.1f,%.1f,%d",(t-startTime)/1e6,p.x-origin.x,p.y-origin.y,count);
            for(int i=0;i<2;i++){
                if(i<count) fprintf(out,",%d,%.4f,%.4f",data[i].state,data[i].x,data[i].y);
                else fputs(",,,",out);
            }
            fputc('\n',out);
        }
        last=p;
    }
done:
    pthread_mutex_unlock(&lock);
}
static int receive(void *dev,Touch *data,int n,double t,int frame) {
    sample(data,n);
    return 0;
}
static void message(NSString *text) {
    NSAlert *a=[NSAlert new];
    a.messageText=text;
    [a runModal];
}
int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        [NSApp activateIgnoringOtherApps:YES];
        NSAlert *intro=[NSAlert new];
        intro.messageText=@"Measure right-edge swipes";
        intro.informativeText=@"Keep Swipe to Control running. After Start, swipe from the right edge several times over 20 seconds. Close Control Center between swipes. Only relative pointer movement, contact positions, states and timing are saved locally in build/SwipeProbe.csv.";
        [intro addButtonWithTitle:@"Start"];
        [intro addButtonWithTitle:@"Cancel"];
        if ([intro runModal]!=NSAlertFirstButtonReturn) return 0;
        void *lib=dlopen("/System/Library/PrivateFrameworks/MultitouchSupport.framework/MultitouchSupport",RTLD_NOW);
        void *(*create)(void)=lib?dlsym(lib,"MTDeviceCreateDefault"):NULL;
        void (*subscribe)(void *,Callback)=lib?dlsym(lib,"MTRegisterContactFrameCallback"):NULL;
        int (*start)(void *,int)=lib?dlsym(lib,"MTDeviceStart"):NULL;
        void *dev=create?create():NULL;
        if(!dev || !subscribe || !start){ message(@"Trackpad unavailable.");return 1; }
        NSString *path=[NSBundle.mainBundle.bundlePath.stringByDeletingLastPathComponent stringByAppendingPathComponent:@"SwipeProbe.csv"];
        umask(0077);
        out=fopen(path.fileSystemRepresentation,"w");
        if(!out){message(@"Cannot save data. Run SwipeProbe from the project build folder.");return 1;}
        fprintf(out,"ms,dx,dy,count,state1,x1,y1,state2,x2,y2\n");
        subscribe(dev,receive);
        if(start(dev,0)){message(@"Could not start the trackpad listener.");return 1;}
        pthread_mutex_lock(&lock);
        last=NSEvent.mouseLocation;
        startTime=now();
        ready=true;
        pthread_mutex_unlock(&lock);
        dispatch_source_t timer=dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER,0,0,dispatch_get_main_queue());
        dispatch_source_set_timer(timer,DISPATCH_TIME_NOW,4000000,500000);
        dispatch_source_set_event_handler(timer,^{sample(NULL,-1);});
        dispatch_resume(timer);
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,20*NSEC_PER_SEC),dispatch_get_main_queue(),^{
            dispatch_source_cancel(timer);
            pthread_mutex_lock(&lock);
            ready=false;
            fclose(out);
            pthread_mutex_unlock(&lock);
            message(tail ? @"Saved SwipeProbe.csv. You can close this window." : @"No right-edge contacts received.");
            [NSApp terminate:nil];
        });
        [NSApp run];
    }
    return 0;
}
