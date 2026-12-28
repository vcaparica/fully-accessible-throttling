# sound_peaks.py FILE: how clearly the derby's two sounds stand out in a recording made with rec.exe
import sys
import numpy as np
f=open(sys.argv[1],'rb'); r,ch=np.frombuffer(f.read(8),'<i4'); x=np.frombuffer(f.read(),'<f4').reshape(-1,ch)
m=x.mean(1); print('peak %.2f rms %.3f'%(abs(x).max(),np.sqrt((m**2).mean())), 'clipped samples', int((abs(x)>=0.999).sum()))
n=1024; h=240; w=np.hanning(n); k=(len(m)-n)//h
S=np.empty((k,n//2+1),'f4')
for i in range(k): S[i]=abs(np.fft.rfft(m[i*h:i*h+n]*w))
fr=np.fft.rfftfreq(n,1/r); db=lambda a:20*np.log10(a+1e-9)
for name,fs in (('wood 220',(220,)),('wood 440',(440,)),('metal 1320',(1320,)),('metal 3300',(3300,)),('empty 900',(900,)),('empty 2300',(2300,))):
    b=np.argmin(abs(fr-fs[0])); e=db(S[:,b-1:b+2].max(1))
    # rise: how far each onset stands above the 100 ms before it
    g=20; rise=e[g:]-np.array([np.median(e[max(0,i-g):i]) for i in range(g,len(e))])
    on=[i for i in range(1,len(rise)-1) if rise[i]>8 and rise[i]==rise[max(0,i-10):i+11].max()]
    print(name,'level median %.0f'%np.median(e),'onsets over 8 dB: %.1f a second'%(len(on)/(len(m)/r)),'typical height %.0f dB'%(np.median(rise[on]) if on else 0))
