"""Nebula: loudness, pitches, endless sustain, clicks and stability of every world."""
import sys, numpy as np
from concurrent.futures import ProcessPoolExecutor
from scipy.signal import butter, sosfilt
from test_dsp import Mu, FS, db, rms, pluck
W=("strings","organ","stars","rewind","abyss","wormhole","shatter","aurora"); sil=lambda s: np.zeros(int(s*FS)); Z=lambda i:(i+.5)/8
bp=lambda y,a,b: sosfilt(butter(4,[a,b],'band',fs=FS,output='sos'),y)
riff=np.concatenate([pluck(f,FS//2) for f in (110,146.8,196,246.9,164.8,220)]*2)*.6
def go(i):
    u=Mu(); L=[]; bad=[]; n=W[i]
    lv=[]
    for m,c,d in((.4,.7,.4),(0,.7,.4),(1,.7,.4),(.4,.7,0),(.4,.7,.8),(.4,.2,.4),(.4,1,.4)):
        u.setup(4,[d,1,m,c,Z(i)]); y=u.run(riff); lv.append(db(rms(y[FS:])/rms(riff[FS:]))); 
        if abs(y).max()>=.999: L.append(f"   peak {abs(y).max():.2f}")
    L.append("level noon %+.1f | motion 0/1 %+.1f %+.1f | sustain 0/.8 %+.1f %+.1f | colour .2/1 %+.1f %+.1f"%tuple(lv))
    if not -4<lv[0]<3: bad.append("level")
    # pitches: energy round each semitone of a steady 440 Hz tone
    f=np.fft.rfftfreq(1<<17,1/FS); u.setup(4,[.3,1,0,1,Z(i)]); u.run(.2*np.sin(2*np.pi*440*np.arange(3*FS)/FS)); S=0
    for r in range(4): y=u.run(.2*np.sin(2*np.pi*440*(np.arange(1<<17)+0*r)/FS)); S=S+abs(np.fft.rfft(y*np.hanning(1<<17)))**2
    p={s:S[(f>440*2**((s-.6)/12))&(f<440*2**((s+.6)/12))].sum() for s in range(-26,27)}; t=max(p.values()); L.append("pitches (motion 0): "+" ".join(f"{s:+d}:{10*np.log10(v/t):.0f}" for s,v in p.items() if v>t*10**-2.2))
    out=S[(f>60)&(f<12000)].sum()/sum(p.values()); L.append(f"energy outside +-2 octaves {10*np.log10(max(out-1,1e-9)):.0f} dB")
    # endless: keeps going, does not grow, new playing joins in
    u.setup(4,[1,1,.4,.6,Z(i)]); u.run(riff); a=rms(u.run(sil(3))); u.run(sil(30)); b=rms(u.run(sil(3))); u.run(np.tile(riff,8)); u.run(sil(2)); y=u.run(sil(3)); c=rms(y)
    pk=abs(u.run(np.tile(riff*1.6,4))).max(); L.append(f"endless: {db(a):.0f} dB, 30 s later {db(b)-db(a):+.1f}, after 50 s more playing {db(c):.0f} dB, peak {pk:.2f}")
    if db(b)-db(a)<-3 or db(b)-db(a)>.7: bad.append("endless drifts")
    if db(c)>-9: bad.append("endless too loud")
    u.l.sim_knob(0,.3); u.run(sil(9)); q=rms(u.run(sil(1))); L.append(f"turned down: {db(q):.0f} dB after 9 s"); 
    if db(q)>-55: bad.append("does not stop")
    # clicks: low, dark playing must not make treble
    hp=butter(8,7000,'high',fs=FS,output='sos'); x=.3*np.sin(2*np.pi*110*np.arange(6*FS)/FS); q=[]
    for m in(0,.5,1): u.setup(4,[.3,1,m,1,Z(i)]); y=u.run(x); e=sosfilt(hp,y)[2*FS:]; q.append(db(abs(e).max()/rms(y[2*FS:])))
    L.append("treble spikes from a 110 Hz tone, motion 0/.5/1: "+" ".join(f"{v:.0f}" for v in q)); 
    if max(q)>-38: bad.append("clicks")
    u.setup(4,[.4,1,.4,1,Z(i)]); u.run(sil(2)); L.append(f"silence in: {db(rms(u.run(sil(1)))):.0f} dB")
    # first sound after a single pick, and hidden attack
    u.setup(4,[.3,1,.3,.8,Z(i)]); u.run(riff[:FS]); u.run(sil(5)); y=u.run(np.r_[pluck(196,2*FS)*.6,sil(1)]); e=np.sqrt(np.convolve(y**2,np.ones(441)/441,'same')); k=np.argmax(e>.5*e.max())/FS; L.append(f"half loudness {1000*k:.0f} ms after the pick, loudest at {1000*np.argmax(e)/FS:.0f} ms")
    rng=np.random.default_rng(i); 
    for j in range(150): u.l.sim_knob(int(rng.integers(4)),float(rng.choice([0,1,rng.random()]))); y=u.run(rng.uniform(-1,1,int(rng.integers(500,30000)))*rng.random()); assert np.isfinite(y).all() and abs(y).max()<=1
    if u.l.sim_ovf(): bad.append("memory")
    L.append(f"mem {u.l.sim_mem()//1024}K"); return n,L,bad
if __name__=="__main__":
    B=0
    with ProcessPoolExecutor(4) as e:
        for n,L,bad in e.map(go,range(8)): print("==",n,*("\n   "+l for l in L)); B+=len(bad); print("   FAIL "+", ".join(bad) if bad else "   ok")
    print(B,"failures"); sys.exit(bool(B))
