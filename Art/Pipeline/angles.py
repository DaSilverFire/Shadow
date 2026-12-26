"""Eight main views and up to three true orthographic in-betweens per sector."""

NAMES = "S SbW SSW SWbS SW SWbW WSW WbS W WbN WNW NWbW NW NWbN NNW NbW N NbE NNE NEbN NE NEbE ENE EbN E EbS ESE SEbE SE SEbS SSE SbE".split()


def plates(c):
    hs = c["headings"]
    if len(hs) == 32:
        if c["key"] == "yarn":
            yield "", hs[::4]
            yield ".b", hs[2::4]
        else:
            yield "", hs[::2]
        yield ".c", hs[1::2]
    else:
        yield "", hs
