"""Cast, beat markers and attachment points for the second set of costumes."""

# First pose appears when opening the scene. The second marker is the
# follow-through pose. Use --families to include these twelve in the export.
SHOW = {
    "Domino": (22,"Bongo Beat",.418,.826),
    "Latte": (23,"Huh",.513,.643),
    "Yuzu": (24,"This Is Fine",.422,.787),
    "Bean": (25,"Bonk",.251,.646),
    "Ember": (26,"Fox Says",.521,.713),
    "Cinder": (27,"Snow Dive",.468,.735),
    "Frost": (28,"Phone Thief",.54,.607),
    "Dune": (29,"Leaf Mode",.426,.72),
    "Cloud": (30,"Pancake Bun",.457,.616),
    "Button": (31,"Carrot Tax",.281,.549),
    "Clover": (32,"Hat Trick",.487,.621),
    "Maple": (33,"Moon Bunny",.787,.487)
}

PIECES = {
    22:{5:"Headphones",43:"Bongos",44:"Left drumhead",45:"Right drumhead"},
    23:{43:"Question mark",44:"Exclamation left",45:"Exclamation right"},
    24:{5:"Tea leaf",43:"Cup",44:"Flame left",45:"Flame right",46:"Steam left",47:"Steam right"},
    25:{5:"Cap",43:"Button",44:"Squeaker"},
    26:{5:"Headphones",43:"Mic stand",44:"Microphone",45:"Note one",46:"Note two",47:"Note three"},
    27:{5:"Ski cap",43:"Snowbank",44:"Snowball one",45:"Snowball two",46:"Snowball three",47:"Snowball four"},
    28:{2:"Case",43:"Phone",44:"Flash"},
    29:{5:"Maple clip",43:"Gold leaf",44:"Red leaf",45:"Orange leaf",46:"Coral leaf",47:"Green leaf"},
    30:{5:"Stack",43:"Pancake",44:"Butter"},
    31:{5:"Carrot pin",43:"Snack",44:"Crumb one",45:"Crumb two",46:"Crumb three"},
    32:{5:"Ribbon",43:"Magic hat",44:"Gold star",45:"Mint star",46:"Yellow star",47:"Sky star"},
    33:{5:"Moon pin",43:"Rice bowl",44:"Mochi",45:"Star left",46:"Star right"}
}

# Instruments and set pieces stay in the root space. The rest follow Head.
FLOOR = {15,22,24,26,27,28,29,31,32,33}
