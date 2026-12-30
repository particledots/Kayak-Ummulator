#include "core.h"
#include <cstdio>
int main(){ // average OSC frequency (phase advances incl. sync corrections) for a 220 Hz leader, and window depth
 for(float r:{0.47f,0.52f,0.97f,1.04f,1.46f,2.03f}){ printf("osc = %.2f x UFG:",r); for(float D:{0.f,.1f,.25f,.5f,.75f,1.f}){ Engine e(48000,4); P p; p.osc=220*r; p.ufgHz=220; p.damped=D; float a,b; double adv=0,last=0; long N=192000*3; float lo=9,hi=0; for(long i=0;i<N;i++){ e.tick(p,a,b); double d=e.ph-last; d-=std::floor(d+0.5); last=e.ph; if(i>192000){adv+=d; } } printf("  %.3f",adv/2.0/220*1.0);} printf("   (Damped 0 .1 .25 .5 .75 1)\n"); } }
