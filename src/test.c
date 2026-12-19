#include "motion.h"
#include "pacing.h"
#include <assert.h>
#include <stdio.h>
static void check(int sign,int duration,int interval,int units,int delta,int quantum){
    Motion m={0};
    int total=0,events=0;
    for(int t=0;t<duration+interval*11;t+=interval){
        if(t<interval*9)addStep(&m,t,sign*delta,units,0);
        int d=sample(&m,t,duration,quantum);
        assert(d*sign>=0 && d%quantum==0);
        total+=d;
        if(d)events++;
    }
    double expected=sign*delta*9*units/120.0;
    assert(!m.count && fabs(expected-total)<=quantum*.5+1e-6);
    if(delta==120 && quantum==1 && interval<10)assert(events>12);
}
static void checkTiming(int hz){
    Pacer c;
    Motion m={0};
    startClock(&c,0,hz);
    addStep(&m,0,120,360,0);
    int sum=0;
    double wall=0;
    for(int i=0;i<500 && m.count;i++){
        wall=c.deadline+(i==12?85:0.35);
        double before=c.phase;
        double time=frameTime(&c,wall);
        assert(time<=wall+1e-6 && time>before && time-before<=c.period*1.25+1e-6);
        int d=sample(&m,time,420,1);
        assert(d>=0 && d<=ceil(360*2.0*c.period*1.25/420));
        sum+=d;
        double wait=nextDelay(&c,wall+.2);
        assert(wait>0 && wait<=c.period+1e-6);
    }
    assert(sum==360 && !m.count);
}
int main(void){
    int rates[]={120,144,165,180,200,240,280,300,360,480};
    for(int i=0;i<10;i++)checkTiming(rates[i]);
    int times[]={170,420,720};
    for(int sign=-1;sign<=1;sign+=2)
    for(int i=1;i<=34;i++)for(int j=0;j<3;j++){
        check(sign,times[j],i,120,120,1);
        check(sign,times[j],i,360,120,120);
        check(sign,times[j],i,90,15,1);
        check(sign,times[j],i,75,1,1);
    }
    Motion m={0};
    addStep(&m,0,120,120,1);
    assert(m.gain==1);
    int first=sample(&m,40,420,1);
    assert(first>0 && first<120);
    addStep(&m,50,120,120,1);
    assert(m.gain>1 && m.gain<2);
    addStep(&m,51,-120,120,1);
    assert(m.gain==1 && sample(&m,471,420,1)==-120);
    m=(Motion){0};
    int total=0;
    for(int t=0;t<3000;t++){
        addStep(&m,t,1,120,1);
        total+=sample(&m,t,720,1);
    }
    assert(total+sample(&m,4000,720,1)==3000);
    puts("OK");
}
