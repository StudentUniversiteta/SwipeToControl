#include "gesture.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    Gesture g={0};
    Contact a={1,.98,.4}, b={2,.96,.6}, c={1,.77,.4}, d={2,.8,.6};
    #define step(t,n,x,y) (swipe(&g,Right,t,n,x,y)==Matched)
    #define reset() step(0,0,a,b)
    assert(!step(0,1,a,b));
    assert(!step(.05,2,a,b));
    assert(step(.2,2,d,c));
    assert(g.phase == Matched);
    reset();
    assert(!step(0,2,c,d) && !step(.1,2,a,b) && !step(.2,2,c,d));
    reset();
    assert(!step(0,2,a,b) && !step(.6,2,c,d));
    reset();
    assert(!step(0,3,a,b) && !step(.2,2,c,d));
    reset();
    assert(!step(0,2,a,b) && !step(.2,2,c,b));
    reset();
    c.y=.7;
    assert(!step(0,2,a,b) && !step(.2,2,c,d));
    reset();
    a.x=.02; b.x=.04; c.x=.19; c.y=.4; d.x=.2;
    assert(swipe(&g,Right,0,2,a,b)==Rejected);
    for (int edge=Left; edge<=3; edge+=2) {
        reset();
        assert(swipe(&g,edge,0,2,a,b)==Tracking);
        assert(swipe(&g,edge,.2,2,d,c)==Matched);
        assert(swipe(&g,edge,.3,3,a,b)==Matched);
    }
    reset();
    assert(swipe(&g,Left,0,2,a,b)==Tracking);
    a.y+=.03;
    assert(swipe(&g,Left,.05,2,a,b)==Rejected);
    // Additional contact sequences
    // Side-by-side fingers, both arrival orders, both edges and ID orders.
    for (int dir=-1; dir<=1; dir+=2) {
        int edge = dir > 0 ? Left : Right;
        for (int order=0; order<2; ++order) {
            Contact outer={1+order,dir>0?.03f:.97f,.5f};
            Contact inner={2-order,dir>0?.22f:.78f,.5f};
            for (int first=0; first<3; ++first) {
                reset();
                if (first) assert(swipe(&g,edge,0,1,first==1?outer:inner,b)==Waiting);
                assert(swipe(&g,edge,.03,2,inner,outer)==Tracking);
                Contact u=outer, v=inner;
                u.x+=dir*.045f;
                v.x+=dir*.06f;
                assert(swipe(&g,edge,.07,2,u,v)==Matched);
            }
        }
    }
    reset();
    a=(Contact){1,.97,.5}; b=(Contact){2,.78,.5};
    assert(swipe(&g,Right,0,1,a,b)==Waiting);
    a.x=.82;
    assert(swipe(&g,Right,.06,2,a,b)==Tracking);
    a.x-=.03; b.x-=.045;
    assert(swipe(&g,Right,.09,2,a,b)==Matched);
    reset();
    a.x=.83; b.x=.68;
    assert(swipe(&g,Right,0,2,a,b)==Rejected);
    Filter f={true,true};
    assert(consume(&f,false,true,false,false));
    assert(consume(&f,false,false,true,false));
    assert(consume(&f,false,false,true,true));
    assert(!consume(&f,false,false,true,false));
    f.momentum=true;
    assert(!consume(&f,true,false,false,false));
    assert(!consume(&f,false,false,true,false));
    puts("Gesture tests passed");
}
