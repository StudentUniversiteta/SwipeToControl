// Feed local SwipeProbe data into the real recognizer. No global event taps.
// The CSV has no contact IDs. The leading finger is the inner one for
// staggered right-edge entries. Pointer samples are observations, not raw deltas.
#define main synthetic_tests
#include "../scroll_test.c"
#undef main

int main(void) {
    char line[512];
    double previous=-1000, start=0, lastX=0, lastY=0;
    bool entry=false, leaked=false;
    int total=0, passedStarts=0, early=0, startWarps=0;
    expected=Right;
    fire=hit;
    setReduceJump(1);
    setEdges(Right);
    CGEventRef move=CGEventCreateMouseEvent(NULL,kCGEventMouseMoved,CGPointZero,0);
    while (fgets(line,sizeof line,stdin)) {
        double t,x,y;
        int n;
        Touch p[2]={{.id=1},{.id=2}};
        if (sscanf(line,"%lf,%lf,%lf,%d,%d,%f,%f,%d,%f,%f",&t,&x,&y,&n,
            &p[0].state,&p[0].x,&p[0].y,&p[1].state,&p[1].x,&p[1].y)<4) continue;
        if (t-previous>50) {
            receive(NULL,NULL,0,t/1000.,0);
            entry=n==1 && p[0].state==1 && p[0].x>=.99;
            if(entry) total++; startWarps=warps;
            start=t; leaked=false; lastX=lastY=0;
        }
        previous=t;
        if(!entry) continue;
        if(n==2 && p[0].x>p[1].x) {p[0].id=2;p[1].id=1;}
        if(n>=0 && n<=2) receive(NULL,p,n,t/1000.,0);
        if(!leaked && (fabs(x-lastX)>1 || fabs(y-lastY)>1)) {
            if (warps>startWarps) early++;
            CGEventSetLocation(move,CGPointMake(600+x,500-y));
            CGEventSetIntegerValueField(move,kCGMouseEventDeltaX,lround(x-lastX));
            CGEventSetIntegerValueField(move,kCGMouseEventDeltaY,lround(lastY-y));
            int blocked=!pointer(NULL,kCGEventMouseMoved,move,NULL);
            passedStarts+=blocked;
            printf("%.0f ms: first displacement +%.1f ms, tap %s\n",start,t-start,blocked?"blocked":"passed");
            leaked=true;
        }
        lastX=x;lastY=y;
    }
    CFRelease(move);
    printf("%d entries, %d first displacements filtered, %d matches, %d replays\n",total,passedStarts,hits,replays);
    printf("%d pinned before first observed displacement\n",early);
    return !(early==total && total && total==hits && total==passedStarts && !replays);
}
