"""Shared linear paint operations used by old and new coats."""
import numpy as np
from surface import smooth


def rgb(hexcode):
    return np.array([int(hexcode[i:i+2],16) for i in range(0,6,2)],dtype=float)/255.


def blend(a,b,v):
    return a+(b-a)*np.asarray(v)[...,None]


def spot(x,y,z,c,r):
    return 1-smooth(.835,1.08,((x-c[0])/r[0])**2+((y-c[1])/r[1])**2+((z-c[2])/r[2])**2)
