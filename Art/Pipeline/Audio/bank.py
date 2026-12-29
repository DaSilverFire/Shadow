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


def cat_purr():
    # Preserve the two breaths of the model performance and its exact loop length.
    a=source('Purr')
    under=source('Chest')
    t=times(len(a))
    layer(a,under,.17,speed=1.012)
    a=tone(a,32,3000)
    # A little second harmonic brings out each rumble on small laptop speakers.
    chest=tone(a,39,235)
    return fade(a+.42*tone(chest*chest,65,466),.038,.048)


def classic_meow():
    # The desktop players prefer the original 32 kHz WAV. Keep the same
    # recording at 24 kHz for the bank, without the new EQ or reflections.
    with wave.open(str(AUDIO.parents[1]/"Assets/Sounds/meow.wav"), "rb") as f:
        assert (f.getframerate(), f.getnchannels(), f.getsampwidth()) == (32000, 1, 2)
        raw = np.frombuffer(f.readframes(f.getnframes()), dtype="<i2")
    count = len(raw) * RATE // 32000
    spectrum = np.fft.rfft(raw)[:count//2 + 1]
    # Roll the last kHz off smoothly before decimation. Both ends of
    # this clip are silent, so the periodic boundary lies in the quiet.
    freq = np.fft.rfftfreq(count, 1/RATE)
    spectrum *= .5 + .5*np.cos(np.pi*np.clip((freq-11000)/1000, 0, 1))
    pcm = np.rint(np.fft.irfft(spectrum, n=count) * (count/len(raw))).astype("<i2")
    assert len(pcm) == 23040 and pcm[0] == pcm[-1] == 0
    return pcm


def pet_voice(family,voice):
    # New close-mic attacks ride on the authored breath, instead of copying
    # one pitched pulse into every call. Preserve the jaw and event windows.
    if family=='cat':
        if voice=='purr':
            return cat_purr()
        return classic_meow()
    if family=='dog':
        if voice=='bark':
            a=np.zeros(round(.96*RATE))
            # Two natural woofs with different consonants and decay.
            layer(a,source('Wags'),.96,at=.079,speed=1.005,length=.365)
            layer(a,source('Wags'),.77,at=.463,start=.410,speed=.955,length=.418)
            return a
        a=np.zeros(round(1.66*RATE))
        for i,(t,s,g) in enumerate([(.11,.99,.86),(.402,1.04,.78),(.87,.965,.81),(1.18,.932,.74)]):
            layer(a,source('Puppy'),g,at=t,start=i*.285,speed=s,length=.285/s)
        return a
    base=wild.render(family,voice)
    a=base*.32
    def play(name,offset,at,speed,volume,span):
        layer(a,source(name),volume,at=at,start=offset,length=span,speed=speed)
    def chirps(rows):
        for i,t,s,g in rows:
            play('Chip',i*.21,t,s,g,.21/s)
    def fox(rows):
        for i,t,s,g in rows:
            play('FoxCalls',i*.21,t,s,g,.21/s)
    if voice=='yip':
        fox([(0,.18,.85,.94),(2,.484,.71,.76)])
    elif voice=='chuckle':
        fox([(1,.432,.66,.78),(2,.625,.74,.88),(5,.791,.67,.84),(3,1.47,.80,.63),(4,1.677,.66,.78)])
        play('Woodland',0,1.107,1.5,.17,.21)
    elif voice=='sniff':
        for i,t in enumerate([.19,.46,.695]):
            s=(1.78 if family=='rabbit' else 1.26)+[.08,.24,-.03][i]
            play('Woodland',.035,t,s,.86-.135*i,.27/s)
            play('Felt',.05*i,t+.054,1.21,.09,.067)
    elif voice=='thump':
        for i,t in enumerate([.442,.61,1.56]):
            play('Pats',.14*i,t,.65,.63 if i==1 else .97,.18)
        play('Felt',.034,1.51,.93,.21,.2)
    elif voice=='twitter':
        if family=='redPanda':
            fox([(3,.16,1.06,.67),(1,.433,.97,.81)])
            chirps([(3,.626,.69,.65)])
        elif family=='squirrel':
            chirps([(4,.16,.87,.83),(6,.301,.94,.62),(5,.44,.83,.86),(7,.58,.99,.69),(4,.696,.77,.69)])
        else:
            chirps([(4,.16,1.27,.8),(1,.42,1.04,.67),(2,.68,1.16,.78)])
    elif voice=='trill':
        shift=.65 if family=='redPanda' else .84
        for i,t in enumerate([.511,1.49]):
            if family=='redPanda':
                play('Chortle',.40,t,[.73,.91][i],.70,.512)
            else:
                chirps([(i+2,t,shift,.8),(i,t+.168,shift*1.13,.61)])
            play('Breath',.06+i*.4,t+.18,1.34,.16,.22)
    elif voice=='chitter':
        if family=='raccoon':
            play('Chortle',.4,.149,.84,.9,.599)
            chirps([(1,.72,.70,.62)])
        else:chirps([(8,.13,1.15,.8),(4,.276,.92,.69),(5,.39,1.21,.95),(8,.64,.93,.82),(4,.756,1.05,.58)])
    elif voice=='patter':
        for i,t in enumerate([.633,1,1.357,1.735]):
            play('Pats',i*.14,t,1.34,.72,.1)
            play('Bites',.34*(i%3),t+.027,1.62,.23,.152)
    elif voice=='whistle':
        if family=='otter':chirps([(0,.12,.58,.9),(2,.52,.69,.86)])
        else:chirps([(0,.12,.86,1.),(1,.46,.91,.71),(2,.711,.87,.79)])
    elif voice=='peep':
        if family=='otter':chirps([(1,.511,.57,.81),(3,1.43,.64,.88)])
        else:chirps([(7,.49,1.02,.74),(4,.782,1.12,.46),(6,1.51,1.08,.82)])
    elif voice=='dook':
        play('Chortle',0,.128,.935,.84,.39)
        play('Chortle',.40,.539,1.12,.88,.46)
    elif voice=='rustle':
        for i,t in enumerate([.445,1.462]):
            play('Bites',.34*i,t,1.26 if family=='ferret' else .82,.72,.263)
            play('Felt',i*.096,t+.18,.91 if family=='ferret' else .68,.3,.290)
            if family=='ferret':play('Chortle',.20*i,.61+t,.854,.52,.203)
            else:play('Woodland',.03,t+.24,1.14,.41,.24)
    elif voice=='howl':
        a=base*.08
        # Retain the low register of the howl at the shorter animation length.
        sample=source('Woodland')[round(.34*RATE):round(2.64*RATE)]
        # Join successive 65 ms grains near the same phase.
        n=round(.067*RATE); step=round(.017*RATE)
        out=np.zeros(round(.94*RATE))
        win=np.hanning(n)
        for dst in range(0,len(out)-n+1,step):
            src=round(dst*(len(sample)-n-390)/(len(out)-n))
            if dst:
                scores=np.correlate(sample[src:src+360+n//2],out[dst:dst+n//2],mode='valid')
                src+=int(np.argmax(scores))
            out[dst:dst+n]+=sample[src:src+n]*win
        layer(a,fade(out,.032,.11),1,at=.082)
    elif voice=='huff':
        play('Woodland',.0,.433,.83,.89,.40)
        play('Breath',.544,1.25,.63,.84,.518)
    elif voice=='grunt':
        for i,t in enumerate([.163,.506]):
            play('Woodland',.40+i*2.3,t,.69,.95-.07*i,.298)
            play('Woodland',.056,t+.084,.86,.28,.21)
    elif voice=='hum':
        for i,t in enumerate([.54,1.41]):
            play('Woodland',.92+i*2.3,t,.49,.53,.73)
            play('Chest',.66*i,t,.77,.39,.765)
    return fade(a,.002,.045)


def contact(name,take):
    a=foley(name,take)
    if name not in tactile.DURATIONS:
        return a
    rate=(1,.934,1.059)[take]
    # Use different impacts on successive taps. The tactile source supplies
    # the short attack, and the soft resonator contributes the weight.
    a=unit(a)
    if name in ('paw','paws','land','clap','dough','pop','tin'):
        a*=.47 if name!='tin' else .8
        s=source('Pats')
        layer(a,s,.83,start=take*.14,at=.001,speed=rate*(.81 if name=='land' else 1.14),length=.092)
        if name in ('paws','land','clap'):
            layer(a,s,.65,start=.14*(3+take%2),at=.042 if name=='clap' else .066,speed=.88/rate,length=.088)
    elif name in ('roll','leap','spin','stretch','flip','snow','rustle'):
        a*=.55
        t=times(len(a))
        passby=np.interp(t*rate,np.linspace(0,t[-1],len(a)),np.sin(np.pi*t/t[-1])**1.4)
        layer(a,source('Bites'),.48,start=(take+1)*.34,speed=rate*.31,length=.9)
        a*=.2+.87*passby
        if name in ('spin','roll'):
            for i in range(3):
                layer(a,source('Pats'),.52*(1-i*.193),at=(.044+i*.084)*(1.63 if name=='spin' else 1.),start=.14*i,speed=1.21+i*.21,length=.095)
    elif name in ('nibble','leaves','shutter','crunch'):
        a*=.41
        layer(a,source('Bites'),.88,start=.34*take,speed=rate*(1.53 if name=='crunch' else .91),length=.32)
    elif name=='sniff':
        a*=.22
        layer(a,source('Woodland'),.98,start=.04,speed=1.68*rate,length=.143)
    elif name=='buzz':
        layer(a,source('Felt'),.31,speed=.75*rate)
    return a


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
        pcm=a if key == "cat.meow" else master(a,soft,voice)
        samples.append((key,pcm.tobytes()))
    for name in ACTIONS:
        for take in range(TAKES):
            add(name+'.'+str(take),contact(name,take),name in SOFT)
    for family,voices in FAMILIES.items():
        for i,voice in enumerate(voices):
            a=pet_voice(family,voice)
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
