#!/usr/bin/env python3
"""Build the shared effect variations and voices from the local source clips."""
import hashlib
import json
import struct
import sys
import wave
from pathlib import Path

import numpy as np
import instruments
import tactile
import wild

RATE=24000
AUDIO=Path(__file__).resolve().parents[2]/"Audio"
ACTIONS="""paw paws roll spin land pop nibble boop leap stretch highPing lowPing tonic third fifth sixth chord sniff drumL drumR flam question clink squeak yipUp yipDown snow shutter leaves flip crunch chime dough buzz tin bubble rustle twinkle clap""".split()
FAMILIES={"cat":("meow","purr"), "dog":("bark","pant"), **wild.FAMILIES}
TAKES=3
SOFT={'paw','paws','nibble','purr'}
assert len(ACTIONS)==39 and len(FAMILIES)==14
assert set(ACTIONS)==set(instruments._LENGTH_MS)|set(tactile.DURATIONS)


def source(name):
    path = AUDIO/"Purr.wav" if name=="Purr" else AUDIO/"Materials"/(name+".wav")
    with wave.open(str(path),"rb") as f:
        assert f.getframerate()==RATE and f.getnchannels()==1 and f.getsampwidth()==2
        a = np.frombuffer(f.readframes(f.getnframes()),dtype='<i2').astype(np.float64)
    return unit(a-a.mean())


def unit(a):
    return a/max(1e-12,np.max(np.abs(a)))


def times(n):
    return np.arange(n)/RATE


def fade(a, front=.001, back=.012):
    i=np.arange(len(a))
    u=np.minimum(1,np.minimum(i/(RATE*front),i[::-1]/(RATE*back)))
    return a*(u*u*(3-2*u))


def tone(a,lo,hi):
    # Smooth spectral tilt with zero padding so the release cannot wrap to the transient.
    n=len(a)+1800
    f=np.fft.rfftfreq(n,1/RATE)
    h=1/(1+(lo/np.maximum(1,f))**4)/(1+(f/hi)**6)
    return np.fft.irfft(np.fft.rfft(a,n)*h,n)[:len(a)]


def layer(a,s,volume,at=0,speed=1,start=0,length=None):
    i=round(at*RATE)
    n=min(len(a)-i, round((len(s)-start*RATE)/speed),round(length*RATE) if length else len(a))
    if n>2:
        part=np.interp(start*RATE+np.arange(n)*speed,np.arange(len(s)),s)
        a[i:i+n]+=volume*fade(unit(part),.0007,.007)


def foley(name,take):
    a=(tactile if name in tactile.DURATIONS else instruments).render(name,take).copy()
    variation=[1.,.964,1.047][take]
    if name in ('paw','paws','land','drumL','drumR','flam','clap'):
        material=source("Tap")
        layer(a,material,.29 if name in ('paw','paws') else .15,
              start=[0,.409,.818][take],speed=variation*(.93 if name=='land' else 1.61),length=.085)
        if name in ('paws','land'):
            layer(a,material,.17,at=.053 if name=='paws' else .079,start=.409,speed=1.44*variation)
    if name in ('roll','leap','stretch','snow','rustle','spin','flip'):
        layer(a,source('Felt'),.27 if name in ('roll','rustle') else .14,
              start=take*.042,speed=variation*(.72 if name=='spin' else 1.28))
    if name in ('nibble','crunch','leaves','rustle','shutter'):
        s=source("Leaves" if name in ('leaves','rustle') else 'Crackle')
        layer(a,s,.33 if name!='shutter' else .11,start=[.01,.054,.08][take],speed=variation)
    if name in ('dough','land','boop','pop','bubble','tin'):
        layer(a,source("Bounce"),.17,speed=variation*(2.3 if name in ('bubble','boop') else .95))
    if name in ('tin','clink','chime','highPing','lowPing'):
        layer(a,source("Cup"),.12 if name=='clink' else .05,speed=variation*.68)
    return a


def puppy(bark):
    # Match the two jaw beats or four separate breaths of the existing dog rig.
    rng=np.random.default_rng(7190+int(bark))
    a=np.zeros(round((.96 if bark else 1.66)*RATE))
    attacks=[(.119,.268,342,1),(.482,.334,284,.83)] if bark else [
        (.18,.197,185,.90),(.469,.235,203,1),(.96,.178,196,.74),(1.21,.251,179,.84)]
    sample=source("Yap" if bark else "Breath")
    for j,(at,dur,fundamental,strength) in enumerate(attacks):
        n=round(dur*RATE)
        t=times(n)
        x=t/dur
        breath=np.exp(-((x-.26)*3.7)**2)
        color=np.interp(x,np.linspace(0,1,29),rng.normal(0,.05,29))
        freq=fundamental*(.74+.42*breath-.25*x+color+.028*np.sin(150*t))
        phase=np.cumsum(freq)/RATE
        rough=1+.29*np.sin(phase*np.pi)+.13*np.cos(t*213)
        folds=np.maximum(0,np.sin(phase*2*np.pi))**3*rough
        noise=rng.normal(0,.47,n)
        air=unit(tone(noise,124,4600))
        raw=folds+(.52+.55*x)*air if bark else air
        shaped=np.zeros(n)
        for base,opening,band,gain in [(440,385,369,1.),(1120,337,462,.76),(2680,-394,580,.26)]:
            omega=(2*np.pi/RATE)*(base+opening*breath)
            r=np.exp(-np.pi*band/RATE)
            x1=x2=0.
            for i,(c,s) in enumerate(zip(np.cos(omega),np.sin(omega))):
                x1,x2=2*r*c*x1-r*r*x2+raw[i]*(1-r)*s,x1
                shaped[i]+=x1*gain
        shaped=unit(np.tanh((5.3 if bark else 2)*shaped))
        if bark:
            layer(shaped,sample,.54,start=.014,speed=[.715,.598][j])
            shaped+=.12*np.sin(np.pi*phase)*rough+.25*air+.22*tone(air,250,1100)
        else:
            layer(shaped,sample,.47,start=[.071,.75,1.21,.225][j],speed=1.18)
            shaped = tone(shaped, 135, 3260)
        env=np.minimum(x*(9 if bark else 5),1)*(1-x)**(1.65 if bark else 1.27)
        a[round(at*RATE):round(at*RATE)+n]+=fade(shaped*env,.003,.013)*strength
    return a


def cat(meow):
    if meow:
        a=np.zeros(round(.96*RATE))
        layer(a,source('Mew'),.83,at=.009,speed=.884)
        return a
    # Preserve the two breaths of the model performance and its exact loop length.
    a=source('Purr')
    under=source('Chest')
    t=times(len(a))
    layer(a,under,.17,speed=1.012)
    a=tone(a,32,3000)
    # A little second harmonic brings out each rumble on small laptop speakers.
    chest=tone(a,39,235)
    return fade(a+.42*tone(chest*chest,65,466),.038,.048)


def master(a,soft=False,voice=False):
    assert np.all(np.isfinite(a))
    # A few diffuse early reflections put voices and impacts in the same
    # little wood-lined room. Keep transients distinct with no long echo.
    dry=tone(a,32 if voice else 55,6980)
    wood=tone(dry,135,3430)
    a=dry.copy()
    for delay,amp in ((.0063,.078),(.0117,-.057),(.0189,.044),(.0296,.031),(.0487,-.024),(.0679,.016)):
        step=round(delay*RATE)
        if step<len(a): a[step:]+=wood[:-step]*amp
    if voice:
        a+=.13*tone(dry,135,1520)
    a=fade(a-a.mean(),.003 if voice else .00086,.019 if voice else .007)
    # Round peaks gently, preserve the envelope and leave room for overlapping cues.
    a=np.tanh(unit(a)*(1.31 if voice else 1.62))
    level=np.sqrt(np.mean(a*a))
    gain=min((7900 if soft else 11100)/np.abs(a).max(),(1670 if soft else 2175)/level)
    pcm=np.rint(a*gain).astype('<i2')
    assert pcm[0]==pcm[-1]==0 and 200<np.abs(pcm).max()<=11100
    return pcm


def fnv(data):
    check=2166136261
    for b in data:
        check=((check^b)*16777619)&0xffffffff
    return check


def write(folder):
    folder.mkdir(parents=True,exist_ok=False)
    samples=[]
    def add(key,a,soft,voice=False):
        pcm=master(a,soft,voice)
        samples.append((key,pcm.tobytes()))
    for name in ACTIONS:
        for take in range(TAKES):
            add(name+'.'+str(take),foley(name,take),name in SOFT)
    for family,voices in FAMILIES.items():
        for i,voice in enumerate(voices):
            if family=='cat': a=cat(i==0)
            elif family=='dog': a=puppy(i==0)
            else: a=wild.render(family,voice)
            add(family+'.'+voice,a,voice in SOFT,True)
    header=struct.pack('<8sIIII',b'SHDWSFX1',RATE,len(ACTIONS),TAKES,len(FAMILIES))
    cursor=len(header)+12*len(samples)
    table,body=bytearray(),bytearray()
    info={}
    for name,data in samples:
        count=len(data)//2
        table.extend(struct.pack('<III',cursor,count,fnv(data)))
        info[name]=dict(offset=cursor,frames=count)
        body.extend(data)
        cursor+=len(data)
    assert len(info)==145 and len(set(d for _,d in samples))==145
    bank=header+table+body
    (folder/'Companion.sfx').write_bytes(bank)
    meta={'sha256':hashlib.sha256(bank).hexdigest(),'rate':RATE,'frames':len(body)//2,'bytes':len(bank),'sounds':info}
    (folder/'Companion.json').write_text(json.dumps(meta,indent=2)+'\n')
    print('Verified',len(samples),'different takes,',len(bank),'bytes,',meta['sha256'])


if __name__=='__main__':
    write(Path(sys.argv[1]))
