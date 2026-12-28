"""Cast, beat markers and attachment points for the second set of costumes."""

# First pose appears when opening the scene. The second marker is the
# follow-through pose. A suffix casts one actor in a second role.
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
    "Maple": (33,"Moon Bunny",.787,.487),
    "Jun": (34,"Bamboo Buffet",.462,.712),
    "Saffron": (35,"Very Fierce",.482,.705),
    "Cedar": (36,"On a Roll",.416,.63),
    "Jun@lantern": (37,"Lantern Walk",.537,.724),
    "Bandit": (38,"Trash Panda",.573,.692),
    "Nutmeg": (39,"Snack Bandit",.532,.668),
    "Ash": (40,"Wash Day",.485,.736),
    "Bandit@sleuth": (41,"Night Shift",.585,.778),
    "Shadow@cheer": (42,"Clap Club",.28,.34),
    "Onyx": (43,"Lead Singer",.423,.737),
    "Brook": (44,"Pearl Diver",.367,.683),
    "Skipper": (45,"Spa Otter",.434,.647),
    "Noodle": (46,"Disco Dook",.44,.71),
    "Churro": (47,"Pretzel Twist",.514,.708)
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
    33:{5:"Moon pin",43:"Rice bowl",44:"Mochi",45:"Star left",46:"Star right"},
    34:{5:"Sprig",43:"Leafy stem",44:"Short stem",45:"Bud",46:"Tip",47:"Leaf"},
    35:{5:"Sunflower",43:"Bee",44:"Left wing",45:"Right wing"},
    36:{5:"Plate",43:"Nigiri",44:"Star left",45:"Star right"},
    37:{5:"Blossom",43:"Perch",44:"Lantern",45:"Firefly one",46:"Firefly two",47:"Firefly three"},
    38:{5:"Lid",43:"Tin",44:"Sparkle left",45:"Sparkle right"},
    39:{5:"Beanie",43:"Jar",44:"Cookie",45:"Chip",46:"Crumb",47:"Chocolate"},
    40:{5:"Duckling",43:"Basin",44:"Bubble one",45:"Bubble two",46:"Bubble three",47:"Bubble four"},
    41:{5:"Deerstalker",43:"Lens",44:"Pawprint one",45:"Pawprint two",46:"Pawprint three",47:"Jewel"},
    42:{5:"Star rosette",43:"Ribbon.L",44:"Ribbon.R"},
    43:{5:"Headset and microphone"},
    44:{5:"Goggles and snorkel"},
    45:{5:"Rolled towel and tangerine"},
    46:{5:"Headphones",43:"Mirror ball"},
    47:{5:"Pretzel"}
}

# Instruments and set pieces stay in the root space. The rest follow Head.
FLOOR = {15,22,24,26,27,28,29,31,32,33,34,35,37,38,39,40,41}
