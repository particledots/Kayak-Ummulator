import numpy as np, subprocess
def spec(m,s,d,h,f0,mr=1,os=4):
    subprocess.run(['./render','static','t.f32',str(os),str(m),str(s),str(d),str(h),str(f0),str(mr)],check=True)
    x=np.fromfile('t.f32','<f4').reshape(-1,2)[48000:144000,0]*np.blackman(96000); return abs(np.fft.rfft(x))**2
def cls(X,f0):
    k=np.arange(len(X))/2; aud=(k>15)&(k<16000); tot=X[aud].sum()
    def fr(g): r=abs(((k+g/2)%g)-g/2); return X[aud&(r<=2)].sum()/tot
    if fr(f0)>.999: return '1'
    for n in (2,3,4,5):
        if fr(f0/n)>.995: return str(n)
    return 'c'
f0=240
for h in (0,.3):
    print('FBPM2 shape',h,' rows=Depth .1..1, cols=Shift 0..1   1=normal 2-5=locked to f/2..f/5 c=chaotic')
    for d in np.linspace(.1,1,10): print('%.1f '%d,' '.join(cls(spec(1,s,d,h,f0),f0) for s in np.linspace(0,1,11)))
X=spec(7,0,1,0,240); a=[10*np.log10(X[int(240*2*n)-3:int(240*2*n)+4].sum()) for n in range(1,9)]; print('FBPM depth 1 harmonics dB',np.round(np.array(a)-a[0],1),' saw',np.round(-20*np.log10(np.arange(1,9)),1))
X=spec(7,0,0,0,240); print('centre THD dB', round(10*np.log10((X.sum()-X[474:487].sum())/X.sum()),0))
