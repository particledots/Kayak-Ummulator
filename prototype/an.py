import numpy as np, subprocess, matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
from scipy.signal import spectrogram
fs=48000
def load(n): return np.fromfile(n,'<f4').reshape(-1,2)
fig,ax=plt.subplots(5,2,figsize=(17,22))
for i,n in enumerate(['fbpm','2op','xpm','pulsar','drone']):
    x=load(n+'.f32'); f,t,S=spectrogram(x[:,0],fs,nperseg=4096,noverlap=3072)
    ax[i,0].pcolormesh(t,f,10*np.log10(S+1e-12),vmin=-110,vmax=-30,shading='auto'); ax[i,0].set_ylim(40,20000); ax[i,0].set_yscale('symlog',linthresh=1000); ax[i,0].set_title(n)
    r=np.array([np.sqrt((x[k:k+4800]**2).mean()) for k in range(0,len(x),4800)]); p=np.array([abs(x[k:k+4800]).max() for k in range(0,len(x),4800)])
    ax[i,1].plot(np.arange(len(r))/10,20*np.log10(r+1e-6),label='rms');ax[i,1].plot(np.arange(len(p))/10,20*np.log10(p+1e-6),label='peak');ax[i,1].legend();ax[i,1].set_ylim(-40,12);ax[i,1].grid()
    d=np.abs(np.diff(x[:,0],2)); print(n,'peak %.2f'%abs(x).max(),'rms %.1f'%(20*np.log10(np.sqrt((x**2).mean()))),'corr %.2f'%np.corrcoef(x.T)[0,1],'finite',np.isfinite(x).all(),'dc %.4f'%x.mean())
plt.tight_layout(); plt.savefig('spec.png',dpi=65)
# aliasing: integer relations, energy away from harmonics. f chosen on a bin
def alias(m,s,d,h,f0,mr,os):
    subprocess.run(['./render','static','t.f32',str(os),str(m),str(s),str(d),str(h),str(f0),str(mr)],check=True)
    x=load('t.f32')[48000:96000,0]*np.blackman(48000); X=abs(np.fft.rfft(x))**2; k=np.arange(len(X)); g=f0 if mr==int(mr) else f0*0.5
    r=np.abs(((k+g/2)%g)-g/2); on=(r<=4); aud=(k>20)&(k<16000); return 10*np.log10(X[aud&~on].sum()/X[aud].sum()+1e-20)
print('inharmonic residue dB (alias or real chaos)')
for f0 in (110,440,1760):
  for nm,m in (('FBPM',7),('2OP',6),('XPM',5)):
    print(f0,nm,[ '%s:%.0f/%.0f'%(l,alias(m,*a,f0,2,4),alias(m,*a,f0,2,8)) for l,a in (('centre',(0,0,0)),('depth.5',(0,.5,0)),('depth1',(0,1,0)),('shift',(.5,.3,0)),('shape',(0,.3,.6)),('all1',(1,1,1)))])
