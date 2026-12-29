"""Make the short Wild Studio listening sample from the shipping PCM, offline."""
from pathlib import Path
import sys
import numpy as np
from preview import Mix, RATE, sample

# Keep each call on its own. Remove only the idle time either side of it.
program = (
    ("paw.0", "paw.1", "dog.bark", "cat.meow", "fox.yip", "fox.chuckle"),
    ("ferret.dook", "squirrel.twitter", "hamster.peep", "guineaPig.whistle"),
    ("rabbit.thump", "redPanda.trill", "raccoon.chitter", "otter.peep"),
    ("skunk.sniff", "wolf.howl", "bear.grunt"),
    ("roll.0", "nibble.1", "clap.0", "tonic.0", "third.1", "fifth.2", "sixth.0", "chord.1"),
)
def main(dest):
    events=[]
    current=.16
    for row in program:
        for key in row:
            x=sample(key)
            active=np.flatnonzero(abs(x)>max(abs(x))*.015)
            first=max(0,active[0]-950)
            last=min(len(x),active[-1]+1500)
            events.append((round(current*RATE),key,x[first:last]))
            current+=(last-first)/RATE+.12
        current+=.21
    mix=Mix(current)
    for i,(at,key,x) in enumerate(events):
        duration=len(x)
        ramp=np.linspace(0,1,120)
        x[:120]*=ramp
        x[-120:]*=ramp[::-1]
        mix.pcm[at:at+duration]+=x[:,None]
        mix.count+=1
        print(f"{at/RATE:.3f} {key}")
    mix.save(dest)

if __name__=="__main__":
    main(Path(sys.argv[1]))
