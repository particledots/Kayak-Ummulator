// Kayak Ummulator sound prototype. Written from the K-ACCUMULATOR manual 1.1.0 block diagrams. Not plugin code.
#pragma once
#include <cmath>
#include <algorithm>
#include <vector>
static inline double wrap(double x){ return x-std::floor(x); }
static inline float clampf(float x,float a,float b){ return x<a?a:(x>b?b:x); }
static inline float lerp(float a,float b,float t){ return a+(b-a)*t; }
// sin(2 pi x) for any x, polynomial, error < 1e-6
static inline float S(float x){
  x -= std::floor(x+0.5f);                 // -0.5..0.5
  float y = x>0.25f?0.5f-x:(x<-0.25f?-0.5f-x:x);
  float z=y*y;
  return y*(6.28318530718f+z*(-41.3417022404f+z*(81.6052492761f+z*(-76.7058597531f+z*(42.0586939449f-z*15.0946425768f)))));
}
static inline float C(float x){ return S(x+0.25f); }
struct Tpt1{ float s=0; inline float lp(float x,float g){ float G=g/(1+g), v=(x-s)*G, y=v+s; s=y+v; return y; } };
struct Smooth{ float v=0,c=0.001f; bool first=true; float next(float t){ if(first){v=t;first=false;} v+=c*(t-v); return v; } };

struct Vec{ float harm=0,fold=0, fb1=0,fb2=0,fbCut=0, mpm=0,mCut=0, xpm=0,xCut=0, sig=0, fmnt=0, asym=0; };
static inline Vec mix(const Vec&a,const Vec&b,float t){ Vec r; const float*pa=&a.harm,*pb=&b.harm; float*pr=&r.harm; for(int i=0;i<12;i++) pr[i]=lerp(pa[i],pb[i],t); return r; }
// ring order clockwise from the top
enum { FMNT,FBPM2,TWOOP2,XPM2,ASYM,XPM,TWOOP,FBPM };
static inline Vec node(int n,float s,float d,float h){
  Vec v; float ad=std::fabs(d);
  switch(n){
    case FBPM:  v.harm=s; v.fold=h; v.fb1=1.12f*ad; v.fbCut=lerp(0.f,5.f,ad); break;
    case TWOOP: v.harm=s; v.fold=h; v.mpm=6.f*ad*ad+0.8f*ad; v.mCut=lerp(0.f,5.f,ad); break;
    case XPM:   v.harm=s; v.fold=h; v.mpm=4.f*ad*ad+0.8f*ad; v.mCut=lerp(0.f,5.f,ad); v.xpm=3.0f*ad*ad+0.4f*ad; v.xCut=lerp(-1.f,4.f,ad); break;
    case ASYM:  v.harm=.35f*s; v.fold=.4f*h; v.asym=d*3.f; v.mCut=5.f; break;
    case XPM2:  v.mpm=9.f*ad*ad; v.mCut=lerp(5.f,-1.f,s); v.xpm=5.f*h*h; v.xCut=lerp(-1.f,4.f,h); break;
    case TWOOP2:v.fold=h; v.mpm=6.f*ad*ad+0.8f*ad; v.mCut=lerp(0.f,5.f,ad); v.sig=std::min(1.f,2*s); v.fb1=std::max(0.f,2*s-1)*1.3f; v.fbCut=3.f; break;
    case FBPM2: v.fold=h; v.fb2=40.f*ad*ad; v.fbCut=lerp(5.f,-1.5f,s); break;
    case FMNT:  v.harm=s; v.fmnt=ad; v.sig=std::min(1.f,2*h); v.fb2=std::max(0.f,2*h-1)*3.f; v.fbCut=0.f; break;
  } return v;
}
struct P{ // instantaneous controls
  float morph=FBPM, osc=110, shift=0,depth=0,shape=0,stretch=1,damped=0;
  float shA=0,dpA=0,spA=0; float modHz=110; float modBlend=0; int m1=1,m2=2; float biasHz=0;
  float ufgHz=1, skew=.5f, ushape=1; float level=1;
};
struct Engine{
  double sr; int os;  float isr;
  double ph=0,psi=0,mph=0,uph=0,bias=0,foldPsi=0; float syncR=0; float U=0;
  Tpt1 fbA,fbB,ml,mc,xl; float lastS=0,lastX=0; float env=0;
  Engine(double base,int o):sr(base*o),os(o){ isr=(float)(1.0/sr); }
  static float ufgShape(float x,float s){ // Fig 8.1 order: linear, sine, raised cosine, exponential
    float a=x, b=S(0.25f*x), c=0.5f-0.5f*C(0.5f*x), e=(std::exp(5.f*x)-1.f)*(1.f/147.413159f);
    if(s<1) return lerp(a,b,s); if(s<2) return lerp(b,c,s-1); return lerp(c,e,std::min(1.f,s-2)); }
  inline void tick(const P&p,float&outS,float&outC){
    // ---- UFG
    double uinc=p.ufgHz*isr; uph+=uinc; bool wrapped=false; double ago=0;
    if(uph>=1){ uph-=1; wrapped=true; ago=uph/uinc; }
    float mn=std::min(0.5f,std::max(0.02f,(float)(uinc*6*4))); float sk=clampf(p.skew,mn,1-mn);
    float x=uph<sk?(float)uph/sk:(1.f-(float)uph)/(1.f-sk); U=ufgShape(x,p.ushape);
    float s=clampf(p.shift+p.shA*U,0,1), d=clampf(p.depth+p.dpA*U,-1,1), h=clampf(p.shape+p.spA*U,0,1);
    float mo=p.morph-8*std::floor(p.morph/8); int n0=(int)mo; Vec v=mix(node(n0&7,s,d,h),node((n0+1)&7,s,d,h),mo-n0);
    // ---- phases
    float inc=p.osc*isr; float D=p.damped;
    // damped sync: each leader cycle leaves a phase correction that is released fast (hard) or slowly (soft glide)
    if(wrapped&&D>0){ float w=(float)(ph-std::floor(ph+0.5)); float want=(float)ago*inc; float amt=std::min(1.f,D*4.f); syncR=-(w-want)*amt; }
    if(syncR!=0){ float tau=std::pow(1-D,3.f)*0.25f/std::max(1.f,p.ufgHz)*isr; tau=0; float tSamp=1.5f*os/4 + std::pow(1-D,3.f)*0.5f*(float)(1.0/std::max(1e-9,uinc)); float st=syncR*(1.f-std::exp(-1.f/tSamp)); (void)tau; ph+=st; syncR-=st; if(std::fabs(syncR)<1e-7f) syncR=0; }
    ph=wrap(ph+inc); psi=wrap(psi+p.stretch*inc); bias=wrap(bias+p.biasHz*isr);
    // ---- Mod
    float xg=std::tan(std::min(1.4f,3.14159265f*std::min(p.modHz*std::exp2(v.xCut),12000.f)*isr));
    float xpmv=v.xpm>0? v.xpm*0.159155f*xl.lp(lastX,xg):0; mph=wrap(mph+p.modHz*isr);
    float mt=(float)mph+xpmv; float mS=(1-p.modBlend)*S(p.m1*mt)+p.modBlend*S(p.m2*mt); float mC=(1-p.modBlend)*C(p.m1*mt)+p.modBlend*C(p.m2*mt);
    float mg=std::tan(std::min(1.4f,3.14159265f*std::min(p.modHz*std::exp2(v.mCut),14000.f)*isr));
    float mL=ml.lp(mS,mg), mCc=mc.lp(mC,mg);
    // Carson-style limit: keep the PM sidebands inside the audible band
    float fmm=p.modHz*((1-p.modBlend)*p.m1+p.modBlend*p.m2);
    float idxMax=std::max(0.f,(18000.f-p.osc*(1+s*8))/std::max(20.f,fmm)-1.f);
    float pm=std::min(v.mpm,idxMax)*mL + std::min(std::fabs(v.asym),idxMax)*mL;
    // ---- self feedback, one pole and two pole
    float fg=std::tan(std::min(1.4f,3.14159265f*std::min(p.osc*std::exp2(v.fbCut),12000.f)*isr));
    float a1=fbA.lp(lastS,fg), a2=fbB.lp(a1,fg); 
    float self=v.fb1*a1+v.fb2*a2;
    // ---- harmonic shift: blend of harmonics n and n+1, stretched to 1+S(n-1)
    float top=std::min(25.f,std::max(0.f,(16000.f/std::max(1.f,p.osc)-1)/p.stretch));
    float k=std::min(v.harm*v.harm*17.f+v.harm*8.f,top); int n=(int)k; float f=k-n; f=f*f*(3-2*f);
    float rn=std::sqrt(1.f+n), rn1=std::sqrt(2.f+n);
    float base=(float)ph; float q=0.159155f;
    float t1=base+n*(float)psi+q*(pm*rn*(n?0.8f:1.f)+self), t2=base+(n+1)*(float)psi+q*(pm*rn1*0.8f+self);
    float sS=(1-f)*S(t1)+f*S(t2), sC=(1-f)*C(t1)+f*C(t2);
    float norm=1.f/std::sqrt((1-f)*(1-f)+f*f); norm=lerp(1.f,norm,.7f); sS*=norm; sC*=norm;
    // ---- harmonic fold: the shift's sine and cosine are the angle of a second pair at harmonic m
    float yS=sS,yC=sC;
    if(v.fold>0){
      float mk=std::min(v.fold*v.fold*11.f,std::max(0.f,(14000.f/std::max(1.f,p.osc)-3)/p.stretch)); int m=(int)mk; float g=mk-m; g=g*g*(3-2*g);
      float I=q*(0.6f+2.2f*std::min(1.f,v.fold*2)); float w=std::min(1.f,v.fold*4); w=w*w*(3-2*w);
      float pp=q*(pm+self);
      float b1=base+m*(float)psi+pp+(float)bias, b2=b1+(float)psi;
      float aS=I*sS, aC=I*sC;
      float fS=(1-g)*S(b1+aS)+g*S(b2+aS), fC=(1-g)*S(b1+0.25f+aC)+g*S(b2+0.25f+aC);
      float nn=1.f/std::sqrt((1-g)*(1-g)+g*g); fS*=nn; fC*=nn;
      yS=lerp(sS,fS,w*0.85f); yC=lerp(sC,fC,w*0.85f);
    }
    // ---- raised cosine VCA (FMNT and Asym)
    float am=1;
    if(v.fmnt>0){ float kk=v.fmnt*v.fmnt*30.f; am*=std::exp(kk*(C(base+q*self)-1.f)*0.5f)*(1+1.2f*v.fmnt); }
    if(v.asym!=0){ float a=std::min(std::fabs(v.asym),idxMax); am*=std::exp((v.asym>0?a:-a)*mCc-a)*(1+0.6f*a); }
    // ---- pulsar AM from the UFG
    float gate=1-D+D*U;
    float zS=yS*am*gate, zC=yC*am*gate;
    if(v.sig>0){ float dr=1+7*v.sig*v.sig; auto th=[&](float u){u*=dr; u=clampf(u,-4.9f,4.9f); float u2=u*u; return u*(135135+u2*(17325+u2*(378+u2)))/(135135+u2*(62370+u2*(3150+28*u2)));}; zS=lerp(zS,th(zS),std::min(1.f,v.sig*4)); zC=lerp(zC,th(zC),std::min(1.f,v.sig*4)); }
    lastS=clampf(yS,-1.5f,1.5f); lastX=lastS*am;
    outS=zS*p.level; outC=zC*p.level;
  }
};
