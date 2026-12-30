#include "core.h"
#include "tzulator/Decimator.h"
#include <cstdio>
#include <functional>
#include <string>
#include <chrono>
static float ss(float t,float a,float b){ float x=clampf((t-a)/(b-a),0,1); return x*x*(3-2*x); }
static float ud(float t,float a,float m,float b){ return t<m? ss(t,a,m):1-ss(t,m,b); }
typedef std::function<void(float,P&)> Fn;
static std::vector<float> run(Fn fn,double secs,int os,double sr=48000){
  Engine e(sr,os); tzulator::Decimator L,R; L.prepare(sr,os); R.prepare(sr,os); int N=(int)(secs*sr); std::vector<float> o(2*N); float a[8],b[8]; P p,q; bool first=true;
  double xl=0,yl=0,xr=0,yr=0; const double dc=1-2*M_PI*5/sr;
  for(int i=0;i<N;i++){ if(i%16==0){ fn((float)(i/sr),q); if(first){p=q;first=false;} }
    // smooth every continuous control ~5 ms
    float c=0.004f; float*pp=(float*)&p; (void)pp;
#define SM(x) p.x+=c*(q.x-p.x)
    SM(morph);SM(osc);SM(shift);SM(depth);SM(shape);SM(stretch);SM(damped);SM(shA);SM(dpA);SM(spA);SM(modHz);SM(modBlend);SM(biasHz);SM(ufgHz);SM(skew);SM(ushape);SM(level); p.m1=q.m1;p.m2=q.m2;
    for(int k=0;k<os;k++) e.tick(p,a[k],b[k]);
    double l=L.process(a), r=R.process(b); yl=l-xl+dc*yl; xl=l; yr=r-xr+dc*yr; xr=r; o[2*i]=(float)yl; o[2*i+1]=(float)yr; }
  return o; }
int main(int c,char**v){
  std::string what=v[1]; 
  Fn fbpm=[](float t,P&p){ p.morph=FBPM; p.osc=110; p.depth=0.85f*ud(t,0.8f,2.8f,4.0f)+0.45f*ss(t,3.6f,4.4f); p.shift=0.62f*ud(t,4.2f,5.8f,7.0f); p.shape=0.9f*ud(t,6.9f,8.5f,9.9f); };
  Fn twoop=[](float t,P&p){ p.morph=TWOOP; p.osc=110; p.modHz=220.35f; p.depth=0.85f*ud(t,0.8f,2.8f,4.0f)+0.4f*ss(t,3.6f,4.4f); p.shift=0.62f*ud(t,4.2f,5.8f,7.0f); p.shape=0.9f*ud(t,6.9f,8.5f,9.9f); };
  Fn xpm=[](float t,P&p){ p.morph=XPM; p.osc=110; p.modHz=110*1.5f*1.003f; p.depth=0.95f*ud(t,0.6f,4.2f,5.4f)+0.5f*ss(t,4.6f,5.6f); p.shift=0.5f*ud(t,5.6f,6.6f,7.6f); p.shape=0.8f*ud(t,7.4f,8.7f,9.9f); };
  Fn pulsar=[](float t,P&p){ p.morph=FBPM; p.damped=1; p.ushape=2; p.skew=0.22f; float g=ss(t,1.2f,4.2f); p.ufgHz=4.f*std::pow(82.407f/4.f,g); p.osc=330.f*std::pow(2.f,1.6f*ud(t,4.4f,6.2f,8.0f)); p.depth=0.35f+0.3f*ud(t,6.5f,8.f,9.6f); p.shape=0.45f*ud(t,7.6f,8.8f,9.9f); };
  Fn drone=[](float t,P&p){ p.osc=55; p.modHz=55.11f; p.morph=6.f-0.45f*ud(t,1,5,9); p.depth=0.38f; p.ufgHz=0.23f; p.ushape=2; p.skew=0.45f; p.shift=0.12f; p.shA=0.16f; p.shape=0.10f; p.spA=0.22f; p.biasHz=0.11f; p.modBlend=0.35f; };
  if(what=="cpu"){ 
    Fn heavy=[](float t,P&p){ p.morph=std::fmod(t*1.7f,8.f); p.osc=220; p.modHz=331; p.depth=.7f; p.shift=.5f; p.shape=.6f; p.damped=.6f; p.ufgHz=37; p.modBlend=.4f; p.shA=.2f;p.spA=.2f;p.dpA=.2f; p.biasHz=.3f; p.stretch=1.7f; };
    for(int os:{2,4,8}){ double best=1e9; for(int k=0;k<3;k++){ auto t0=std::chrono::steady_clock::now(); auto o=run(heavy,5,os); double dt=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count(); best=std::min(best,dt/5*100); double pk=0; for(float x:o) pk=std::max(pk,(double)std::fabs(x)); if(k==0) printf("peak %.2f ",pk);} printf("%dx: %.2f%% of one core\n",os,best);} return 0; }
  int os=c>3?atoi(v[3]):4; Fn f= what=="fbpm"?fbpm: what=="2op"?twoop: what=="xpm"?xpm: what=="pulsar"?pulsar:drone;
  if(what=="static"){ float mo=atof(v[4]),sh=atof(v[5]),de=atof(v[6]),sp=atof(v[7]),fr=atof(v[8]),mr=atof(v[9]); f=[=](float,P&p){p.morph=mo;p.shift=sh;p.depth=de;p.shape=sp;p.osc=fr;p.modHz=fr*mr;}; auto o=run(f,3,os); FILE*g=fopen(v[2],"wb"); fwrite(o.data(),4,o.size(),g); fclose(g); return 0; }
  auto o=run(f,10,os); FILE*g=fopen(v[2],"wb"); fwrite(o.data(),4,o.size(),g); fclose(g);
}
