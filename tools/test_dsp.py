"""Measure every effect through the real engine. One process per effect."""
import ctypes, sys, pathlib, time, shutil, os, tempfile
import numpy as np
from concurrent.futures import ProcessPoolExecutor
R = pathlib.Path(__file__).resolve().parent.parent; FS = 44100
NAMES = ["plate","hall","room","spring","nebula","wow","drive","delay","mod"]
class Mu:
    def __init__(s, lib="mu.dll"):
        s.l = ctypes.CDLL(str(R/"build"/lib)); s.l.sim_knob.argtypes=[ctypes.c_int, ctypes.c_float]
        for f in ("sim_in","sim_out"): getattr(s.l,f).restype = ctypes.POINTER(ctypes.c_float)
        s.i = np.ctypeslib.as_array(s.l.sim_in(),(65536,)); s.o = np.ctypeslib.as_array(s.l.sim_out(),(65536,))
    def setup(s, m, k): s.l.sim_init(); s.knobs(k); s.l.sim_mode(m); s.run(np.zeros(FS//2))
    def knobs(s, k): [s.l.sim_knob(i, float(v)) for i,v in enumerate(k)]
    def run(s, x):
        r=[]
        for a in range(0,len(x),65536):
            c=x[a:a+65536]; s.i[:len(c)]=c; s.l.sim_run(len(c)); r.append(s.o[:len(c)].copy())
        return np.concatenate(r)
db=lambda v:20*np.log10(max(float(v),1e-12)); rms=lambda x:np.sqrt(np.mean(np.square(x,dtype=float)))
def rt60(h):
    e=np.cumsum(h[::-1].astype(float)**2)[::-1]; e=10*np.log10(e/e[0]+1e-30)
    a,b=np.argmax(e<-5),np.argmax(e<-30); return (b-a)/FS*60/25 if b>a else float('nan')
def pluck(f,n,amp=.35):
    t=np.arange(n)/FS; return amp*sum(np.sin(2*np.pi*f*k*t)/k*np.exp(-t*(1.5+k*.6)) for k in range(1,12))
def test(m):
    u=Mu(); L=[]; bad=[]; rng=np.random.default_rng(1)
    guitar=np.tile(np.concatenate([pluck(f,FS//2) for f in (110,146.8,196,246.9)]),3)*.6
    u.setup(m,[.5]*5); y=u.run(guitar); L.append(f"noon level {db(rms(y))-db(rms(guitar)):+.1f} dB, peak {abs(y).max():.2f}, mem {u.l.sim_mem()/1024:.0f}K")
    u.setup(m,[.5,1,.5,.5,.5]); y=u.run(guitar); L.append(f"wet-only {db(rms(y))-db(rms(guitar)):+.1f} dB")
    if u.l.sim_ovf(): bad.append("MEMORY OVERFLOW")
    if m<5:
        for d in (0,.5,1):
            k=[d,1,0,.8,.5]
            if m==4: k=[d,1,.6,.8,0]
            u.setup(m,k); x=np.zeros(FS*(4 if d<1 else 25)); x[0]=.5; h=u.run(x); 
            s=f"decay {d}: RT60 {rt60(h):.2f}s"
            if d==.5:
                w=int(.02*FS); seg=h[int(.1*FS):int(.1*FS)+FS//4]
                loc=np.sqrt(np.convolve(seg**2,np.ones(w)/w,'same')); s+=f", density {np.mean(abs(seg)>loc)/.3173:.2f} (1=smooth)"
                z=abs(np.fft.rfft(h[int(.15*FS):int(.15*FS)+65536]*np.hanning(65536) if len(h)>65536+.15*FS else h)); f=np.fft.rfftfreq(65536,1/FS); q=20*np.log10(z[(f>150)&(f<3000)]+1e-12)
                s+=f", ringing peak {q.max()-10*np.log10(np.mean(10**(q/10))):.1f} dB"
            L.append(s)
    # stability: extreme corners with loud noise, then silence
    worst=0; tail=0
    corners=[[1,1,a,b,c] for a in (0,1) for b in (0,1) for c in (0,.5,1)]
    nt={6:8,7:7,8:8}.get(m)
    if m==4: corners=[[1,1,b,c,(i+.5)/8] for i in range(8) for b in (0,1) for c in (0,1)]
    if nt: corners=[[1,1,a,b,(i+.5)/nt] for i in range(nt) for a in (0,1) for b in (0,1)]
    for k in corners:
        u.setup(m,k); y=u.run(np.concatenate([rng.uniform(-.9,.9,FS*3),np.zeros(FS*6)]))
        if not np.isfinite(y).all(): bad.append(f"NaN at {k}")
        worst=max(worst,abs(y).max()); a,b=rms(y[FS*4:FS*5]),rms(y[FS*8:])
        if b>a*1.05 and b>1e-3 and not(m==7 and int(k[4]*7) in(1,2)): bad.append(f"grows at {k}: {db(a):.0f}->{db(b):.0f}")
        dc=abs(y[FS*8:].mean()); 
        if dc>3e-3: bad.append(f"DC {dc:.4f} at {k}")
    L.append(f"extremes: peak {worst:.2f}")
    # clicks: switch effect, turn knobs and stomp during silence-free sine; compare HF energy with steady state
    t=np.arange(FS*4)/FS; s=.25*np.sin(2*np.pi*220*t); u.setup(m,[.5]*5)
    if m!=6:
        from scipy.signal import butter,sosfilt
        hp=butter(6,9000,'high',fs=FS,output='sos'); a=u.run(s[:2*FS]); u.knobs([.2,.6,.7,.3,.45]); b=u.run(s[2*FS:3*FS]); u.l.sim_on(0); c=u.run(s[:FS]); u.l.sim_on(1); u.l.sim_mode((m+1)%9 if m!=5 else 0); d=u.run(s[:FS])
        f=lambda y:db(abs(sosfilt(hp,y)[3000:]).max()); al=sosfilt(hp,np.concatenate([a,b,c,d])); q=[db(abs(al[i:j]).max()) for i,j in((FS,2*FS),(2*FS,3*FS),(3*FS,4*FS),(4*FS,5*FS))]
        L.append("HF peak dB steady/knobs/stomp/switch "+"/".join(f"{v:.0f}" for v in q))
    if m==6:
        for z,n in [((i+.5)/8,n) for i,n in enumerate(("tape","tube","overdrive","transistor","distortion","fuzz","octave fuzz","wavefolder"))]:
            f0=round(5000*FS/65536*65536/FS)*1.0; N=65536; f0=round(3517/(FS/N))*FS/N
            u.setup(m,[.7,1,.5,.9,z]); y=u.run(.3*np.sin(2*np.pi*f0*np.arange(3*N)/FS))[-N:]; Y=abs(np.fft.rfft(y*np.blackman(N))); kf=round(f0*N/FS); keep=np.zeros(len(Y),bool)
            for h in range(0,7): keep[max(0,h*kf-6):h*kf+7]=1
            L.append(f"{n}: aliasing {db(Y[~keep].max()/Y.max()):.0f} dB")
            lv=[]
            for g in(0,.5,1): u.setup(m,[g,1,.5,.5,z]); y=u.run(guitar); lv.append(f"{db(rms(y))-db(rms(guitar)):+.1f}")
            L.append(f"  level at drive 0/.5/1: {' '.join(lv)} dB")
    if m==7: # echo lands on time, dies away, and the loop stays clean
        for i,n in enumerate(("digital","tape","bbd","modulated","multitap","reverse","ambient")):
            z=(i+.5)/7; u.setup(m,[.6,1,.5,.5,z]); x=np.zeros(8*FS); x[:64]=.4*np.hanning(64); h=u.run(x)
            T=.04*2**3.04; e=np.convolve(h**2,np.ones(400)/400,'same'); pk=np.argmax(e[:int(1.3*T*FS)])/FS
            r=[db(np.sqrt((h[int((j+.6)*T*FS):int((j+1.6)*T*FS)]**2).sum())) for j in range(4)]
            L.append(f"{n}: strongest first echo {1000*pk:.0f} ms (set {1000*T:.0f}), repeats {' '.join(f'{v-r[0]:+.1f}' for v in r)} dB, end {db(rms(h[-FS:])):.0f} dB")
            if i in(0,1,2,3) and abs(pk-T)>.012: bad.append(f"{n} echo at {pk*1000:.0f} ms")
            u.setup(m,[0,1,1,.5,z]); x=np.zeros(4*FS); x[:64]=.4*np.hanning(64); h=u.run(x); e=np.convolve(h**2,np.ones(400)/400,'same'); far=np.max(np.nonzero(e>.02*e.max()))/FS; L.append(f"   longest: last sound at {far:.2f} s")
            if i<5 and not 2.65<far<2.76: bad.append(f"{n} longest time {far:.2f}")
            if i==0: # storage quality, loud and quiet
                for a in(.3,.003):
                    f0=1000; u.setup(m,[0,1,.5,.5,z]); y=u.run(a*np.sin(2*np.pi*f0*np.arange(3*FS)/FS))[-FS:]; t=np.arange(FS)/FS; q=np.exp(-2j*np.pi*f0*t); c=2*np.mean(y*q); L.append(f"   noise under a {db(a):.0f} dB tone: {db(rms(y-(c*np.conj(q)).real)/rms(y)):.0f} dB")
            if i in(1,2): # self-oscillation: sings at full, stays bounded, stops when turned down or bypassed
                u.setup(m,[1,1,.3,.5,z]); y=u.run(np.concatenate([guitar,np.zeros(15*FS)])); a1=db(rms(y[-2*FS:])); u.knobs([.6,1,.3,.5,z]); d1=db(rms(u.run(np.zeros(12*FS))[-FS:]))
                u.knobs([1,1,.3,.5,z]); u.run(guitar); u.l.sim_on(0); b1=db(rms(u.run(np.zeros(20*FS))[-FS:])); u.l.sim_on(1)
                L.append(f"   self-oscillation {a1:.0f} dB, after turning down {d1:.0f}, bypassed {b1:.0f}")
                if not -25<a1<-6: bad.append(f"{n} self-oscillation level")
                if max(d1,b1)>-70: bad.append(f"{n} keeps droning")
                continue
            u.setup(m,[1,1,.3,.5,z]); y=u.run(np.concatenate([guitar,np.zeros(20*FS)])); a1,b1=rms(y[len(guitar)+2*FS:len(guitar)+4*FS]),rms(y[-2*FS:])
            L.append(f"   repeats at max: {db(b1)-db(a1):+.0f} dB over 16 s")
            if b1>a1: bad.append(f"{n} does not die away")
    u.setup(m,[.5]*5); x=rng.uniform(-.3,.3,FS*4); t0=time.perf_counter(); u.run(x); L.append(f"PC time {(time.perf_counter()-t0)/len(x)*1e9:.0f} ns/sample")
    for i in range(nt or 0): u.setup(m,[.5]*4+[(i+.5)/nt]); t0=time.perf_counter(); u.run(x); L.append(f"   type {i}: {(time.perf_counter()-t0)/len(x)*1e9:.0f} ns")
    return m,L,bad
if __name__=="__main__":
    ms=[int(a) for a in sys.argv[1:]] or range(9); fail=0
    with ProcessPoolExecutor(min(5,os.cpu_count()//2)) as ex:
        for m,L,b in ex.map(test,ms):
            print(f"== {NAMES[m]}"); [print("  ",l) for l in L]; [print("   !!",l) for l in b]; fail|=bool(b)
    sys.exit(fail)
