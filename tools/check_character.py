"""Does each effect do the musical thing its knobs promise?"""
import numpy as np
from scipy.signal import hilbert
from test_dsp import Mu, FS, db
u=Mu(); N=65536; f=np.fft.rfftfreq(N,1/FS); fail=0
def spec(y): return abs(np.fft.rfft(y[-N:]*np.hanning(N)))
def band(Y,a,b): return np.sqrt((Y[(f>a)&(f<b)]**2).sum())
def cents(y):
    p=np.diff(np.unwrap(np.angle(hilbert(y))))*FS/2/np.pi; p=np.convolve(p,np.ones(200)/200,'same')[FS:-FS//2]; return 1200*np.log2(np.clip(p,50,900)/330)
long=.25*np.sin(2*np.pi*330*np.arange(8*FS)/FS); P=lambda c:f"{np.percentile(c,1):+.0f} .. {np.percentile(c,99):+.0f} cents"
for n,k in(("wow only, steady",[.5,0,0,1,0]),("wow only, random",[.5,0,0,1,1]),("flutter only",[0,0,.5,1,.5]),("everything off",[0,0,0,1,0])):
    u.setup(5,k); print(f"wow/flutter, {n}:",P(cents(u.run(long))))
def thd(y): Y=spec(y); return 100*np.sqrt(sum(band(Y,330*h-8,330*h+8)**2 for h in range(2,12)))/band(Y,322,338)
print("tape drive 0/.25/.5/.75/1, harmonics:"," ".join(f"{thd((u.setup(5,[0,d,0,1,0]),u.run(long))[1]):.1f}%" for d in(0,.25,.5,.75,1)))
for i,n in enumerate(("tape","tube","overdrive","transistor","distortion","fuzz","octave fuzz","wavefolder")):
    r=[]
    for d in(.2,.7):
        u.setup(6,[d,1,.5,.8,(i+.5)/8]); Y=spec(u.run(long)); H=[db(band(Y,330*h-8,330*h+8)/band(Y,322,338)) for h in range(2,8)]; r.append(" ".join(f"{h:+.0f}" for h in H))
    print(f"drive {n:11s} harmonics 2-7: drive .2 [{r[0]}]  .7 [{r[1]}]")
for d in(.3,.6,1):
    r=[]
    for rate in(.2,.6): u.setup(8,[d,1,rate,0,4.5/8]); r.append(P(cents(u.run(long))))
    print(f"vibrato depth {d}, slow/fast:"," | ".join(r))
def env(y): return np.convolve(abs(hilbert(y)),np.ones(100)/100,'same')[FS:-FS]
for n,z in(("tremolo",5),("rotary",6)):
    for d in(.5,1): u.setup(8,[d,1,.6,.3,(z+.5)/8]); e=env(u.run(long)); print(f"{n} depth {d}: level swing {db(np.percentile(e,1)/np.percentile(e,99)):.0f} dB")
u.setup(8,[1,1,.5,1,7.5/8]); Y=spec(u.run(long)); c=15*2**3.8; print(f"ring mod: sidebands {f[np.argmax(Y)]:.0f} Hz (carrier {c:.0f}, expect {abs(330-c):.0f} or {330+c:.0f}), original {db(band(Y,322,338)/Y.max()):.0f} dB")
rng=np.random.default_rng(3); nz=rng.uniform(-.3,.3,2*FS)
for n,z in(("chorus",0),("ensemble",1),("flanger",2),("phaser",3)):
    u.setup(8,[.7,.5,.4,.6,(z+.5)/8]); y=u.run(nz); s=[]
    for a in range(FS//2,len(nz)-4096,4096):
        Q=lambda q:np.convolve(abs(np.fft.rfft(q[a:a+4096]*np.hanning(4096)))**2,np.ones(12)/12,'same')[15:700]
        s.append(10*np.log10(Q(y)/Q(nz)))
    s=np.array(s); print(f"{n}: comb depth {np.mean(s.max(1)-s.min(1)):.0f} dB, movement {s.std(0).mean():.1f} dB")
# Drive blend: dry and wet must add up at every pitch instead of cancelling
for i,n in enumerate(("tape","tube","overdrive","transistor","distortion","fuzz","octave fuzz","wavefolder")):
    worst=0
    for amp in(.1,.4):
        for d in(.1,.5,.9):
            for fr in(82,165,330,660,1320):
                t=np.arange(FS//2)/FS; q=np.exp(-2j*np.pi*fr*t[-FS//4:])*np.hanning(len(t[-FS//4:])); g=[]
                for b in(0,.5,1): u.setup(6,[d,b,.5,.6,(i+.5)/8]); g.append((u.run(amp*np.sin(2*np.pi*fr*t))[-FS//4:]*q).sum())
                worst=min(worst,db(abs(g[1])/((abs(g[0])+abs(g[2]))/2)))
    print(f"blend {n}: worst cancellation {worst:.1f} dB"); fail|=worst<-6
# Rotary must not comb
u.setup(8,[0,1,.3,0,6.5/8]); y=u.run(nz); a=slice(FS//2,FS//2+65536); w=np.hanning(65536); H=np.convolve(abs(np.fft.rfft(y[a]*w))**2,np.ones(200)/200,'same')/np.convolve(abs(np.fft.rfft(nz[a]*w))**2,np.ones(200)/200,'same')
H=10*np.log10(H[(f>100)&(f<5000)]); print(f"rotary, standing still: response varies {H.max()-H.min():.1f} dB from 100 Hz to 5 kHz"); fail|=H.max()-H.min()>4
raise SystemExit(int(fail))
