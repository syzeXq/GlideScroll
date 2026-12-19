#ifndef GLIDE_PACING_H
#define GLIDE_PACING_H
#include <math.h>

// Deadlines use wall time. Motion uses a separate clock so one late wake
// cannot dump the entire missed distance into one wheel message.
typedef struct { double period,deadline,phase; } Pacer;

static void startClock(Pacer *c,double wall,int hz){
    c->period=1000.0/hz;
    c->phase=wall;
    c->deadline=wall+c->period;
}

static double frameTime(Pacer *c,double wall){
    double lag=wall-c->phase;
    double dt=c->period;
    // Pay down small phase error gradually. Large pauses stretch the
    // animation rather than introducing a spike in velocity.
    double step=dt+fmin(.25*dt,fmax(-.25*dt,(lag-dt)*.12));
    c->phase+=fmax(0,fmin(lag,step));
    return c->phase;
}

static double nextDelay(Pacer *c,double wall){
    c->deadline+=c->period;
    if(c->deadline < wall+c->period*.4)
        c->deadline=wall+c->period*.65;
    return c->deadline-wall;
}
#endif
