"""Editable mouth inserts for the four rabbits. Fit even the whisker pads
to the local shell. Animation uses the existing jaw, never a new bone."""
import numpy as np
from coats import BOOK, rgb
from surface import bridge_head, smooth, surface_y

SHAPES = (0., .055, .14, .235, .32, .43, .57, .73, .85, 1.)


def furs(name, value):
    x, y, z, faces, dye = [], [], [], [], []

    def ribbon(px, bottom, top, height, tone):
        for i, u in enumerate(px):
            k = len(x)
            x.extend((u, u))
            z.extend((bottom[i], top[i]))
            y.extend((height, height))
            dye.extend([rgb(tone)]*2)
            if i:
                faces.append((k-2, k, k+1, k-1))

    sample = np.linspace(-1., 1., 65)
    u = np.abs(sample)
    gap = smooth(.11, .99, value)
    sniff = smooth(0., .037, value)*(1-gap)
    cat = BOOK[name].species=="cat"
    crest = 1.226 if cat else 1.254+.01*sniff
    pad = 4*(np.sqrt(u*u+.011)-.1049)*(1-u)
    top = crest-(.016-.006*gap)*pad+(.004-.008*gap)*u*u
    lower = top+gap*(crest+.004-.076*np.maximum(.0001,1-u*u)**.67-top)
    width = .0105-.005*u**4
    height=.011 if not cat else -.036+.047*smooth(.08,.25,value)
    ribbon((.085 if cat else .073)*sample, np.minimum(top,lower)-width, top+width, height, "3E1E31")
    if not cat:
        ribbon(.0068*sample, crest-.005+0.*u, crest+.035+0.*u, .013, "472131")
    q = np.sqrt(np.maximum(.0003,1-u*u))
    r = .033+.003*sniff
    middle = crest+.04+.004*sniff
    if not cat:ribbon(r*sample, middle-.024*q*(1-u*.703), middle+.013*q, .016, "A04E52")
    if not cat:ribbon(.013*sample-.005, middle+.002-.003*q, middle+.002+.003*q, .019, "EDA19B")
    # A closed mouth hides the tip inside the cheeks.
    centre = crest-.045*gap
    h = .017*gap+.001
    reach = smooth(.15,.44,gap)
    ribbon((.037*gap+.001)*sample,centre-h*q,centre+.77*h*q,.016*reach-.003*(1-reach),"FF7184")
    x, z = np.asarray(x), np.asarray(z)
    field = lambda u,v,w: bridge_head(u,v,w,**BOOK[name].params())
    front = surface_y(x,z-1.484,field)-.664-np.array(y)
    return np.column_stack((x,front,z)).astype("<f4"), faces, np.array(dye)


def mouth(name):
    poses = [furs(name,a) for a in SHAPES]
    return np.stack([p[0] for p in poses]), poses[0][1], poses[0][2]
