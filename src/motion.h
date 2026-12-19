#ifndef GLIDE_MOTION_H
#define GLIDE_MOTION_H
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

// Time in milliseconds. One Windows detent is 120 units.
// Keep the accumulated sub-unit error until the end of a gesture.
typedef struct { double at, distance; } Impulse;
typedef struct {
    Impulse list[256];
    int count, direction;
    double last, gain, wanted, sent, residue;
} Motion;

static double curve(double t) {
    // Blend an immediate response with an integrated velocity 12t(1-t)^2.
    if (t <= 0) return 0;
    if (t >= 1) return 1;
    double r=1-t;
    return 1-r*r*r*(1+2.4*t);
}

static void addStep(Motion *m, double now, int delta, double units, int accel) {
    int dir=delta>0?1:-1;
    double gap=now-m->last;
    int reset=dir!=m->direction || gap>850;
    if (reset) {
        m->count=0; m->direction=dir; m->residue=0;
        m->wanted=m->sent=0; m->gain=1;
    }
    if (reset || !accel || gap>=240 || abs(delta)<120) m->gain=1;
    else {
        // A short variation around the old 125 ms threshold no longer
        // resets the entire boost and produces a dip in speed.
        double intensity=fmin(1.0,fmax(0.0,(145-gap)/95));
        double goal=1+1.75*intensity*intensity*(3-2*intensity);
        double blend=fmin(1.0,0.24+fmax(0.0,gap-100)/180);
        m->gain+=(goal-m->gain)*blend;
    }
    m->last=now;
    double distance=units*(delta/120.0)*m->gain;
    m->wanted+=distance;
    // Combine very dense events without moving the oldest start time.
    if (m->count && (m->count==256 || now-m->list[m->count-1].at<3))
        m->list[m->count-1].distance+=distance;
    else m->list[m->count++]=(Impulse){now,distance};
}

static int sample(Motion *m, double now, int duration, int quantum) {
    if (!m->count) return 0;
    double left=0;
    int keep=0;
    for (int j=0;j<m->count;j++) {
        Impulse p=m->list[j];
        double t=(now-p.at)/duration;
        if (t<1) {
            left+=p.distance*(1-curve(t));
            m->list[keep++]=p;
        }
    }
    m->count=keep;
    double desired=(m->wanted-left+m->residue)*m->direction;
    double rounded=floor(desired/quantum+0.5)*quantum*m->direction;
    int step=(int)(rounded-m->sent);
    m->sent+=step;
    if (!keep) {
        m->residue+=m->wanted-m->sent;
        m->wanted=m->sent=0;
    }
    return step;
}
#endif
