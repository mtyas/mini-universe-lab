"""Footswitch functions in the engine: freeze, tap tempo, speed-up."""
import ctypes, numpy as np
from scipy.signal import butter, sosfilt
from test_dsp import Mu, FS, db, rms, pluck
u=Mu(); u.l.sim_tap.argtypes=[ctypes.c_float]; bad=[]
hp=butter(6,9000,'high',fs=FS,output='sos'); bnd=lambda y,a,b:db(rms(sosfilt(butter(3,[a,b],'band',fs=FS,output='sos'),y)))
def check(ok,m): print("ok  " if ok else "FAIL",m); bad.append(m) if not ok else None
chord=sum(pluck(f,2*FS) for f in(110,164.8,220,277.2))*.3
def sil(s): return np.zeros(int(s*FS))
for m,n in enumerate(("plate","hall","room","spring")):
    for mix in(.5,1):
        for sh in((0,) if m!=4 else (0.01,.99)):
            k=[.3,mix,.0 if m!=4 else sh,.6,.5]; u.setup(m,k); u.run(chord[:FS]); u.l.sim_hold(1); on=u.run(sil(1)); a=u.run(sil(4)); u.run(sil(15)); b=u.run(sil(4))
            L=[bnd(b,lo,hi)-bnd(a,lo,hi) for lo,hi in((80,300),(300,1200),(1200,4000))]; pk=abs(np.r_[on,a,b]).max()
            ck=db(abs(sosfilt(hp,np.r_[on])[2000:]).max())
            # new playing must not enter the frozen sound, but must be heard
            c=u.run(np.r_[chord,sil(1)]); d=u.run(sil(3)); leak=db(rms(d))-db(rms(b)); hear=np.corrcoef(c[:2*FS],chord)[0,1]
            u.l.sim_hold(0); r=u.run(sil(.5)); e=u.run(sil(8)); e2=u.run(sil(2)) ; ck2=db(abs(sosfilt(hp,r)[2000:]).max())
            print(f"  {n} mix {mix} zone {sh}: frozen level {db(rms(a)):.0f} dB, change after 19 s low/mid/high {L[0]:+.1f}/{L[1]:+.1f}/{L[2]:+.1f} dB, leak {leak:+.1f}, peak {pk:.2f}, released to {db(rms(e2)):.0f}")
            check(max(abs(q) for q in L[:2])<1.5 and L[2]>-4 and L[2]<1.5,f"{n}: holds steady"); check(abs(leak)<1,f"{n}: playing over it does not change it"); check(hear>.35,f"{n}: you can hear yourself ({hear:.2f})")
            check(db(rms(e2))<db(rms(a))-25,f"{n}: fades after release"); check(db(rms(a))>-60,f"{n}: something is frozen")
    # twenty minutes would be too slow to run; two minutes shows any slow growth
    u.setup(m,[1,1,.5,1,.5]); u.run(chord); u.l.sim_hold(1); u.run(sil(2)); a=u.run(sil(2)); [u.run(sil(20)) for _ in range(6)]; b=u.run(sil(2)); check(db(rms(b))-db(rms(a))<.5,f"{n}: no growth in 2 minutes ({db(rms(b))-db(rms(a)):+.1f} dB)")
# hold does nothing on wow, drive, delay
x=np.tile(chord,2)
for m in(5,6,7):
    u.setup(m,[.4,.5,.4,.5,.3]); a=u.run(x); u.setup(m,[.4,.5,.4,.5,.3]); u.l.sim_hold(1); b=u.run(x); check(np.array_equal(a,b),f"effect {m}: hold changes nothing")
# hold ends by itself on an effect change
u.setup(1,[.5]*5); u.l.sim_hold(1); u.run(x); u.l.sim_mode(0); u.run(sil(1)); u.run(chord); u.run(sil(20)); check(rms(u.run(sil(1)))<1e-4,"hold ends when the effect changes")
# tap tempo
def echo():
    u.run(sil(20)); z=sil(3); z[0]=.5; y=u.run(z); y[:200]=0; return np.argmax(abs(y))/FS
for z,n in enumerate(("digital","tape","bbd","modulated","multitap","reverse","ambient")):
    u.setup(7,[0,1,.3,.1,(z+.5)/7]); u.l.sim_tap(.5); u.run(sil(6)); t=echo()
    check(abs(t-.5)<.02 or n in("reverse","multitap"),f"tap 500 ms, {n}: echo at {1000*t:.0f} ms")
u.setup(7,[0,1,.3,.5,.05]); t0=echo(); u.l.sim_tap(.75); u.run(sil(3)); t1=echo(); u.l.sim_knob(2,.31); u.run(sil(3)); t2=echo(); u.l.sim_knob(2,.36); u.run(sil(3)); t3=echo(); u.l.sim_knob(2,.3); u.run(sil(3)); t4=echo()
print("  knob/tap/jitter/turned/back ms:",[round(1000*t) for t in(t0,t1,t2,t3,t4)]); check(abs(t1-.75)<.003 and abs(t2-.75)<.003 and abs(t3-.75)>.1 and abs(t4-t0)<.003,"the tapped time stays until TIME is turned")
u.setup(7,[0,1,.3,.5,.05]); u.l.sim_tap(9); check(np.isfinite(u.run(x)).all(),"an absurd tap is limited")
# speed-up
from scipy.signal import hilbert
def rate(y): e=abs(hilbert(y)); e=e[2000:-2000]; e=(e-e.mean())*np.hanning(len(e)); S=abs(np.fft.rfft(e,2**19)); f=np.fft.rfftfreq(2**19,1/FS); q=(f>.3)&(f<30); return f[q][np.argmax(S[q])]
s=.3*np.sin(2*np.pi*440*np.arange(6*FS)/FS)
for z,n in((5,"tremolo"),(6,"rotary")):
    u.setup(8,[.8,1,.25,.2,(z+.5)/8]); a=rate(u.run(s)); u.l.sim_hold(1); u.run(s); b=rate(u.run(s)); u.l.sim_hold(0); u.run(s); u.run(s); c=rate(u.run(s)); check(b>2*a and abs(c-a)<.25*a,f"{n}: {a:.1f} Hz, held {b:.1f} Hz, released {c:.1f} Hz")
rng=np.random.default_rng(1)
for m in range(9):
    for z in range(8 if m in(4,6,8) else 1):
        for i in range(60):
            if i==0: u.setup(m,list(rng.random(4))+[(z+.5)/8])
            u.l.sim_hold(int(rng.integers(2))); u.l.sim_knob(int(rng.integers(4)),float(rng.random())); u.l.sim_on(int(rng.random()>.2)); y=u.run(rng.uniform(-1,1,int(rng.integers(100,20000)))); 
            if not(np.isfinite(y).all() and abs(y).max()<=1): bad.append(f"wild use {m}/{z}"); break
print(len(bad),"failures",bad); raise SystemExit(bool(bad))
