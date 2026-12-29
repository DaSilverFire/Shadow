"""The Hearth collection. Surface fields stay in bind space as ears, fur and paws move."""
from dataclasses import replace

import numpy as np
import grove
from pigments import blend, rgb, smooth, spot

# Parent supplies rig family and volume recipe, never an installed file dependency.
# Each cut adjusts cheek volume, body/ruff, ear shape and brush width independently.
patterns = {
    # reference, breed, fur / bib / points / iris / portrait / rim, cheek, width, tail
    "Dahlia": ("Pesto", "Smoke calico", "F3EEE6 FFFAF0 454253 87B876 FFD1A3 75637A", .122, 1.02, 1.12),
    "Toast": ("Moss", "Flame point", "F3DCBA FFF9EA CD6334 368FC7 AFE6EF 9D5738", .142, .94, 1.16),
    "Scout": ("Brie", "Border collie", "353342 FFFDF4 151324 855038 9FE6D6 625A7A", .117, .89, .92),
    "Dottie": ("Copper", "Lemon beagle", "E4A552 FFF5DF 9E5129 7E4A32 B2E1FF 955339", .117, .96, 1.08),
    "Flint": ("Comet", "Smoky pearl fox", "685D68 F1E7DC 262335 56ACB1 E4CBFF 443946", .143, .89, 1.09),
    "Cocoa": ("Velvet", "Chocolate Dutch", "82402D FFF4D9 502733 965735 FAD5AE 77382A", .154, 1.04, .93),
    "Chili": ("Russet", "Cinnamon red panda", "CE5131 FFE9BF 462126 815B34 FFDB8B 883C2E", .162, 1.06, 1.08),
    "Bramble": ("Dusk", "Silver raccoon", "B7AEAA FFF9ED 332F3C 61948F C2F0CD 646275", .132, 1.03, 1.11),
    "Puddle": ("Reed", "Golden river otter", "AC6636 FFEFC9 542E26 6A4025 C3DFFF 754832", .142, .88, 1.10),
    "Mint": ("Smudge", "Silver mitt ferret", "C4BBBC FFFBF6 666170 536F7B A0EBCD 7B7086", .107, .74, .93),
    "Briar": ("Hazel", "Mahogany squirrel", "773F36 FBD8A9 3D2330 93562E FFDC9E 704231", .137, .834, 1.06),
    "Plum": ("Stripe", "Lavender skunk", "665A71 FFF4F4 33283E 765038 CDD6FF 51415E", .144, .855, 1.06),
    "Chips": ("Boba", "Cinnamon banded hamster", "D47F3F FFFBDE 9C4C2E 63392B F8D99C 8C4532", .219, 1.09, .93),
    "Toffee": ("Crumble", "Chocolate tricolor", "BD7149 FFF2D6 522D2A 634531 F5DCAD 753C28", .198, .99, 1.08),
    "Luna": ("Timber", "Blue gray wolf", "78889D EFF4F7 3A4259 B88131 BDE0FE 51657C", .125, .95, 1.07),
    "Orson": ("Berry", "Spectacled bear", "3E3230 F6D8AB 231B25 9B6035 FFE7A8 63515C", .144, 1.12, .92),
}

def designs(book):
    result = {}
    for name, (parent, breed, tones, cheek, width, brush) in patterns.items():
        d = book[parent]
        length, radii, fur = d.tail
        ear = d.ears
        if name == "Cocoa":
            ear = (.432, .315, 1.142)
        elif name == "Scout":
            ear = (.478, .741, .203, .061, .048, .022, .068)
        elif ear:
            ear = (ear[0]*.974, ear[1]*(1.046 if brush>1 else .953), *ear[2:])
        result[name] = replace(d, breed=breed, pigments=tones, head=(cheek, *d.head[1:]),
                               trunk=(width, *d.trunk[1:]), ears=ear,
                               tail=(length, tuple(r*brush for r in radii), fur))
    return result


def body(p, name, d):
    coat = grove.coat(p, patterns[name][0], d)
    x, y, z = p.T
    a = np.abs(x)
    fur, milk, tip, *_ = d.palette
    socks = smooth(.36, .285, z + .034*np.sin(6*y + 4*x))
    if name == "Dahlia":
        coat = blend(coat, rgb("D47C39"), spot(x,y,z,(.31,.23,1.22),(.43,.39,.49)))
        coat = blend(coat, tip, spot(x,y,z,(.15,-.47,.75),(.36,.24,.19))*.83)
    if name == "Toast":
        coat = blend(fur, milk, smooth(.81,.44,z))
        coat = blend(coat, tip, smooth(.56,.21,z)*.78)
    if name in ("Scout","Dottie"):
        coat = blend(coat, milk, np.maximum(socks, smooth(-.18,-.37,y)))
        if name == "Dottie":
            # Wide lemon saddle with two irregular white pockets.
            coat = blend(coat, fur, .57 * smooth(.73, 1.16, z))
            flank = spot(x, y, z, (.36,.35,.79), (.19,.205,.30))
            nape = spot(x, y, z, (-.29,-.09,1.14), (.32,.262,.37))
            coat = blend(coat, milk, np.maximum(flank, nape))
    if name in ("Cocoa","Chips"):
        band = smooth(.10,.04,y+.052*np.sin(9*x)) if name=="Cocoa" else smooth(.294,.18,abs(y-.17+.06*np.cos(x*7)))
        coat = blend(fur,milk,np.maximum(band,socks))
    if name in ("Briar","Mint","Toffee","Puddle"):
        coat = blend(coat,milk,np.maximum(socks,.94*smooth(.87,.39,z)*smooth(-.31,-.55,y)))
    if name in ("Chili","Bramble","Flint","Luna"):
        coat = blend(coat, tip, .24*smooth(.284,.11,a)*smooth(.91,1.35,z))
    return coat


def face(p, name, d):
    coat = grove.face(p, patterns[name][0], d)
    x,y,z = p.T
    a = np.abs(x)
    fur,milk,tip,*_ = d.palette
    front = smooth(-.07,-.41,y)
    chin = smooth(-.14,-.22,z-.12*a)
    if name == "Dahlia":
        ginger = smooth(.03,-.045, np.hypot((x-.124)*1.3,z-.23)-.31+.026*np.cos(17*y+z))
        coat = blend(coat,rgb("DD8140"),ginger*front)
        coat = blend(coat, milk, smooth(.11,.03,abs(x+.018)+.18*z)*front)
    if name == "Toast":
        blush = smooth(.13,.39,a)*smooth(.12,-.07,z)*front
        coat = blend(coat,tip, np.maximum(smooth(.26,.726,z),.48*blush))
        coat = blend(coat,milk,.8*chin)
    if name in ("Scout","Flint","Luna","Puddle","Briar","Dottie"):
        bib = smooth(.137,.068,a+.134*z+.021*np.sin(10*z))
        coat = blend(coat,milk,np.maximum(bib*smooth(.47,.28,z),chin)*front)
        if name == "Dottie":
            for side,rise in [(-1,.043),(1,.019)]:
                coat = blend(coat,tip,spot(x,y,z,(side*.427,-.38,rise),(.061,.28,.058))*.8)
    if name == "Cocoa":
        split = smooth(.036,-.032, a-.127+.25*z)
        coat = blend(coat,milk,np.maximum(split,chin)*front)
    if name == "Chips":
        coat = blend(coat,milk,.7*chin*front)
    if name == "Toffee":
        coat = blend(coat,tip, smooth(.083,.24,-x)*front*.67)
    if name == "Plum":
        coat = blend(coat,milk,front*smooth(.11,.038,a)*smooth(-.2,.13,z))
    if name == "Orson":
        ring = np.hypot((a-.292)*.86,z+.035)
        spectacles = smooth(.058,.018,abs(ring-.199))
        coat = blend(coat, milk, front*np.maximum(spectacles,.91*smooth(.23,.125,a+.24*z)))
    return coat


def tail(t, name, d):
    fur,milk,tip,*_ = d.palette
    coat = grove.tail(t, patterns[name][0], d)
    if name == "Dahlia":
        coat = blend(tip, rgb("D87F43"), smooth(.24,.32,t)*smooth(.67,.55,t))
    if name in ("Dahlia","Flint","Briar","Luna"):
        coat = blend(coat,milk,smooth(.73,.87,t))
    if name == "Bramble":
        coat = blend(fur,tip,smooth(.11,.66,np.sin(t*31-1.2)))
    return coat
