"""Sample the costume fabrics on the unposed control mesh.

Colours are display RGB in the same units as the painted Coat layer.
The studio softens very small seams to the spacing of the body vertices.
The desktop shader in CatRenderer.swift draws them at pixel resolution.
"""
import numpy as np


def rgb(value):
    return np.array([value >> 16, value >> 8 & 255, value & 255], np.float32) / 255.


def ramp(a, b, v):
    t = np.clip((v - a) / (b - a), 0., 1.)
    return t * t * (3 - 2 * t)


def tint(first, second, amount):
    return first + (second - first) * amount[:, None]


def stripe(x, halfwidth):
    return 1 - ramp(halfwidth - .012, halfwidth + .012, np.abs(x))


def space_coat(dog, fur):
    # Both aliens keep a two-tone pattern, even on floppy ears and tails.
    level = fur @ np.array([.30, .55, .15])
    base = rgb(0x6be397 if dog else 0x88ed59)
    green = tint(rgb(0x26614f), base, ramp(.06, .55, level))
    return tint(green, rgb(0xb8ffbd), .56 * ramp(.69, .98, level))


def costume(code, points, fur):
    if code == 17:  # Toast is a frame. The bib can show through.
        return fur
    px, y, z = points.T
    x = np.abs(px)
    cream = rgb(0xfff6dd)
    slope = z - .774 - .73 * (y + .93) - .17 * x * x
    if code in (18, 19, 21, 23, 25, 29, 47):
        # Geeble's collar, Doge's spotted bandana and the snack scout's scarf.
        width = .079 if code in (18,23) else .105
        drape = 0. if code in (18,23) else .30 * np.clip(1 - x / .42, 0., 1.) * ramp(.56, .76, -y)
        edge = np.minimum(width - slope, slope + width + drape)
        cloth = rgb({18:0x7240bf,19:0x287a95,21:0xe13531,23:0x6a53cc,25:0xe74430,29:0x2d9770,47:0xd33938}[code])
        if code == 19:
            v = 4.2 * slope + .5
            u = np.arctan2(px, -.5 - y) * 3.1831 + np.floor(v) * .5
            distance = np.hypot((u % 1 - .5) * .145, (v % 1 - .5) * .22)
            thread = 1 - ramp(.016, .039, distance)
        elif code == 47:
            thread = .37*(np.sin(39*slope)>0)+.41*(np.sin(34*(px+.45*y))>0)
        else:
            thread = stripe(edge - .039, .013)
        fabric = tint(cloth, cream, .9 * thread)
    else:
        cuff = z - (.445 if code in (16,38) else .392)
        end = .45 - y + .102 * (z - .9)
        hem = np.minimum(end, cuff + (z - .71 - cuff) * ramp(.18, .42, y))
        neck = .146 - slope
        edge = np.minimum(hem, neck)
        front = ramp(.60, .87, -y)
        if code in (14,33,37):
            # Alternating rows of warm and ivory five-point stars.
            v = (z + .81 * x) * 3.21
            u = (y - .28 * z) * 3.38 + .5 * np.floor(v)
            a, b = u % 1 - .5, v % 1 - .5
            radius = .24 + .079 * np.cos(5 * np.arctan2(a, b))
            star = 1 - ramp(radius - .038, radius + .044, np.hypot(a, b))
            thread = tint(cream, rgb(0xffce63), np.floor(v) % 2)
            fabric = tint(rgb({14:0x6347cc,33:0x4f5ca6,37:0x374d87}[code]), thread, star)
            fabric = tint(fabric, cream, np.maximum(stripe(neck - .045, .022), stripe(hem - .046, .024)))
        elif code in (24,27,30,36):
            # Diamonds, sweater snowflakes or a gingham table pattern.
            cloth=rgb({24:0x307d79,27:0xc83342,30:0xbe3a34,36:0xd34a37}[code])
            a,b=3.61*y+.34*x,4.23*z+3.51*x
            if code == 24:
                diamonds=((a-b)%2 < 1)!=((a+b)%2 < 1)
                fabric=tint(.49*cloth,cloth+np.array([.137,.168,.096]),diamonds.astype(float))
                line=np.minimum(np.abs((a-b)%1-.5),np.abs((a+b)%1-.5))
                fabric=tint(fabric,cream,.831*stripe(line,.04))
            elif code == 27:
                u,v=a%1-.5,b%1-.5
                angle=np.arctan2(v,u)
                snow=ramp(.41,.269,np.hypot(u,v))*stripe(np.sin(3*angle),.369)
                fabric=tint(cloth,cream,np.maximum(snow,stripe(hem-.053,.026)))
            else:
                amount=(np.sin(a*6.28)>0)*.36+(np.sin(b*6.28)>0)*.44
                fabric=tint(cloth,cream,amount)
        elif code in (26,28,31,32,34,41):
            cloth=rgb({26:0x513aa3,28:0x4f598d,31:0x508e60,32:0x282040,34:0x357953,41:0x9a643e}[code])
            edge=np.minimum(hem,neck)
            collar=(1-ramp(.072,.12,x-.47*(z-.534)))*front
            if code in (26,32):
                fabric=tint(cloth,cream,np.maximum(collar,stripe(hem-.061,.031)))
                ribbon=np.hypot((x-.117)*.79,z-.708)
                fabric=tint(fabric,rgb(0xf55380),front*ramp(.105,.065,ribbon))
            else:
                piping=np.maximum(stripe(x-.206,.043)*front,stripe(hem-.063,.044))
                fabric=tint(cloth,cream,.79*piping)
                studs=front*ramp(.049,.022,np.hypot(x-.215,z-.617))
                fabric=tint(fabric,rgb(0xf5c44b),studs)
        elif code in (43,46):
            # Fine concert bars and orbiting diamonds use rest coordinates.
            a,b=4.1*y+.28*x,5.3*z+3.72*x
            if code==43:
                u=a*2
                band=ramp(.92,.85,z-.36*x-.141*np.cos(np.floor(u)*4.71))
                line=stripe(u%1-.5,.22)*band
                fabric=tint(rgb(0x302257),tint(rgb(0x64f2df),rgb(0xf44fb3),np.floor(u)%2),line)
            else:
                diamond=ramp(.275,.165,np.abs(a%1-.5)+np.abs(b%1-.5))
                fabric=tint(rgb(0x483898),cream,diamond)
            fabric=tint(fabric,rgb(0xffc443),np.maximum(stripe(hem-.057,.021),stripe(neck-.051,.018)))
        elif code in (15,39,35,40,44,45):
            stripe_y = np.sin(20 * (-y + z * .50) + .8)
            knit = rgb({15:0x38bddf,35:0xffb729,39:0x293953,40:0x3e93cb,44:0x1a7594,45:0x85e1cc}[code])
            thread = rgb(0x282035) if code==35 else cream
            fabric = tint(knit, thread, .91 * ramp(.33, .63, stripe_y))
            if code==40:
                fabric=tint(fabric, rgb(0xe84149), front*stripe(x-.162*(z-.426),.032))
            fabric = tint(.85 * knit, fabric, ramp(.09, .113, edge))
        elif code in (16,38):
            yellow = rgb(0xffce29 if code==16 else 0x2c887d)
            fabric = tint(yellow, .64 * yellow, front * stripe(x, .018))
            piping = np.maximum(stripe(end - .13, .045), stripe(cuff - .10, .027) * ramp(.26, .53, -y))
            fabric = tint(fabric, cream, piping)
            stud = np.hypot(px - .049, ((z + .027) * 6 % 1 - .5) / 6)
            fabric = tint(fabric, rgb(0x2e293d), front * (1 - ramp(.02, .043, stud)))
        else:
            assert code in (20,22,42)
            blue = rgb({20:0x275fc8,22:0x1a9994,42:0xc41e48}[code])
            jacket = tint(cream, blue, ramp(.70, .91, z - .06 * front))
            fabric = tint(blue, jacket, ramp(.095, .113, edge))
            rib = np.maximum(stripe(hem - .049, .017), stripe(neck - .064, .017))
            badge = 1 - ramp(.08, .107, np.hypot(px + .215, z - .716))
            fabric = tint(fabric, cream, np.maximum(rib, front * np.maximum(stripe(x, .028), badge)))
    fabric *= (.8 + .2 * ramp(.00, .039, edge))[:, None]
    return tint(fur, fabric, ramp(-.012, .012, edge))
