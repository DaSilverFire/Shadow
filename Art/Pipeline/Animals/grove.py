"""The Grove collection, built in the same rest space as the first eight families.

Each recipe shares the skeleton, paw contacts and an eye atlas with the donor.
Sizes are in the rest skeleton's units. The coats are fields evaluated on the
final surface, so the markings survive any combination of skinning and posing.
"""

from dataclasses import replace
import numpy as np
import forest
import riverside
from pigments import blend, rgb, spot
from surface import bowl, rabbit_ear, smooth


# Dark rims sit inside each pinna. Width, ear angle and muzzle length are
# independent of the tone of the coat.
def designs(D, book):
    result = {}

    def make(name, species, breed, tones, head, trunk, tail, ears, nose, shape, base="Koda"):
        result[name] = D(base, species, breed, tones, head, trunk, tail, ears, nose, shape)

    # Each plume has a thin root, a soft outer fan and a narrow counter-curved tip.
    for name, breed, colors, style, ear, width, tail in [
        (
            "Hazel",
            "Red squirrel",
            "C45423 FFE2B5 713021 673721 FFC284 87432C",
            "tuft",
            (0.465, 0.569, 0.143, 0.251, 0.277, 0.012, 0.018),
            0.907,
            1.04,
        ),
        (
            "Pecan",
            "Eastern gray squirrel",
            "888790 FFF2D9 353445 564330 A2E6BF 484858",
            "squirrel",
            (0.437, 0.535, 0.16, 0.192, 0.402, 0.021, 0.023),
            0.946,
            1.09,
        ),
        (
            "Soot",
            "Black squirrel",
            "383747 C2B3AD 141520 D0782C D2B8FF 6B5974",
            "squirrel",
            (0.459, 0.56, 0.137, 0.206, 0.338, 0.007, 0.031),
            0.914,
            0.97,
        ),
    ]:
        make(
            name,
            "squirrel",
            breed,
            colors,
            (0.177, 0.57, width, 0.752, 0.174),
            (0.784, 0.114, 0.182, 0.12),
            (
                11.86,
                tuple(
                    tail * q
                    for q in (0.098, 0.14, 0.193, 0.231, 0.274, 0.291, 0.286, 0.255, 0.182, 0.085)
                ),
                0.085,
            ),
            ear,
            0.746,
            style,
        )
    for name, breed, colors, radius, mane in [
        ("Stripe", "Striped skunk", "262634 F7EFE4 161521 823F2B DDC1FF 5C5270", 0.292, 0.16),
        ("Petal", "Spotted skunk", "433842 FFF7ED 201C2B 4A372B FFBDAA 685265", 0.235, 0.121),
        ("Mallow", "Hooded skunk", "38334B F8F5FF 171826 6B4538 A9D8FF 544962", 0.314, 0.187),
    ]:
        make(
            name,
            "skunk",
            breed,
            colors,
            (0.124, 0.512, 0.93, 0.836, 0.193),
            (0.906, mane, 0.076, mane),
            (
                11.64,
                (0.11, 0.18, 0.223, 0.259, radius, radius + 0.032, radius + 0.048, radius, 0.237, 0.159),
                0.084,
            ),
            (0.483, 0.44, 0.163, 0.164, 0.34, 0.037, 0.017),
            0.862,
            "skunk",
        )

    # Broad low shoulders meet a narrow nose. A cavy has no external tail,
    # so its final joint and fur stay completely inside the rump.
    for name, breed, colors, cheek, crown, torso, tiny in [
        (
            "Nibbles",
            "Golden hamster",
            "DA8C41 FFF1DA 83402C 482130 FFCA72 B36139",
            0.207,
            0.562,
            1.017,
            0.156,
        ),
        (
            "Sesame",
            "Winter white hamster",
            "DFDFE4 FFFCF6 777183 34293A B3D9FF 79748E",
            0.218,
            0.586,
            1.044,
            0.132,
        ),
        (
            "Boba",
            "Panda hamster",
            "302832 FFFFFB 181722 6B3929 FFBDCE 58425A",
            0.188,
            0.579,
            1.002,
            0.151,
        ),
    ]:
        make(
            name,
            "hamster",
            breed,
            colors,
            (cheek, crown, 0.956, 0.73, 0.18),
            (torso, 0.082, 0.177, 0),
            (1.12, (0.075, 0.087, 0.062, 0.043), 0),
            (0.457, 0.511, tiny, 0.168, 0.241, 0.015, 0.027),
            0.666,
            "hamster",
        )
    for name, breed, colors, cheeks, ruff, tufts, ear in [
        (
            "Crumble",
            "Tricolor guinea pig",
            "BC662F FFEEDD 332832 442330 FFCD91 673E39",
            0.159,
            0.049,
            0,
            0.181,
        ),
        (
            "Fudge",
            "Abyssinian guinea pig",
            "9B482E F5B468 432331 35252B FFB596 5D352B",
            0.172,
            0.123,
            0.162,
            0.149,
        ),
        (
            "Wisp",
            "Silkie guinea pig",
            "F1DDC4 FFFFF5 A27357 512F39 D9C7FF 835A55",
            0.209,
            0.169,
            0.197,
            0.173,
        ),
    ]:
        make(
            name,
            "guineaPig",
            breed,
            colors,
            (cheeks, 0.528, 1.018, 0.764, 0.226),
            (1.041, ruff, 0.145, tufts),
            (0.17, (0.027, 0.034, 0.021), 0),
            (0.569, 0.311, ear, 0.151, 0.74, -0.039, 0.044),
            0.676,
            "cavy",
        )
    for name, breed, colors, span, ruff, hair in [
        ("Timber", "Gray wolf", "736D69 FAEBCE 363137 FFA844 C5D6F8 4C4244", 1.012, 0.167, 0.182),
        ("Tundra", "Arctic wolf", "E1E5F0 FFFDF7 A9B6D2 458AB7 B9E2FF 7889A2", 1.039, 0.205, 0.212),
        ("Nova", "Black wolf", "3B394A 82777B 191828 E39735 FFD591 564F65", 0.962, 0.132, 0.153),
    ]:
        make(
            name,
            "wolf",
            breed,
            colors,
            (0.095, 0.603, span, 0.951, 0.228),
            (1.013, ruff, 0.046, hair),
            (11.818, (0.146, 0.181, 0.205, 0.223, 0.225, 0.202, 0.15, 0.096, 0.055), 0.064),
            (0.467, 0.909, 0.262, 0.059, 0.052, -0.008, 0.034),
            1.003,
            "wolf",
        )
    for name, breed, colors, tall, reach, width, cheek in [
        ("Honey", "Brown bear", "965732 EFB77B 522C26 493029 FFD784 5F3930", 0.205, 0.829, 1.08, 0.203),
        ("Bjorn", "Polar bear", "F0EADC FFFFFA C2C6CF 373340 B1DAFF 78849A", 0.157, 0.867, 1.019, 0.133),
        (
            "Berry",
            "American black bear",
            "363541 D5A476 191922 B07548 F1B8DF 52485E",
            0.184,
            0.826,
            1.052,
            0.172,
        ),
    ]:
        make(
            name,
            "bear",
            breed,
            colors,
            (cheek, 0.615, width, reach, 0.288),
            (1.195, 0.139, 0.103, 0),
            (1.87, (0.109, 0.132, 0.136, 0.095, 0.071), 0.023),
            (0.489, 0.505, 0.188, tall, 0.524, 0.016, 0.012),
            1.26,
            "bear",
        )

    make(
        "Moss",
        "cat",
        "Silver mackerel tabby",
        "ACAEB6 FFF7EB 524D57 74AE63 B5E4B5 5A5866",
        (0.114, 0.571, 1.01, 0, 0),
        (0.991, 0.048, 0.091, 0),
        (11.69, (0.076, 0.078, 0.081, 0.076, 0.062), 0.021),
        (0.444, 0.821, 0.241, 0.052, 0.024, 0.017, 0.035),
        1,
        "tabby",
        "Pebble",
    )
    make(
        "Pesto",
        "cat",
        "Turkish Van",
        "F8F0DF FFFFF8 AC502B 419EC2 A7DAFF 95664B",
        (0.143, 0.595, 0.978, 0, 0),
        (0.942, 0.136, 0.102, 0.15),
        (11.34, (0.091, 0.127, 0.153, 0.167, 0.176, 0.124, 0.079), 0.045),
        (0.503, 0.788, 0.246, 0.044, 0.054, 0.016, 0.04),
        1,
        "van",
        "Pebble",
    )
    make(
        "Copper",
        "dog",
        "Beagle",
        "BA6032 FFF4DD 332937 804725 FFC280 853E2C",
        (0.096, 0.554, 0.974, 0.859, 0.251),
        (0.911, 0.061, 0.043, 0),
        (9.52, (0.095, 0.105, 0.113, 0.093, 0.069, 0.047), 0.016),
        None,
        0.973,
        "beagle",
        "Pepper",
    )
    make(
        "Brie",
        "dog",
        "Rough collie",
        "C57837 FFF7E3 623733 58322F CEE6B0 7F4828",
        (0.096, 0.568, 0.946, 0.942, 0.192),
        (0.928, 0.212, 0.081, 0.22),
        (11.33, (0.134, 0.178, 0.191, 0.224, 0.208, 0.167, 0.103), 0.066),
        (0.457, 0.834, 0.207, 0.062, 0.056, 0.029, 0.085),
        0.974,
        "collieRuff",
    )

    # In-family variants. Retain the distinctive bowl ears, whisker pads,
    # folded ears or cheek fans, changing the weight and colour breaks.
    def cousin(name, ref, breed, tones, **changes):
        result[name] = replace(book[ref], breed=breed, pigments=tones, **changes)

    cousin(
        "Comet",
        "Cinder",
        "Platinum fox",
        "9897A4 FFFFF5 45404D 8CB4FA D8D1FF 66667E",
        head=(0.148, 0.577, 0.977, 0.889, 0.205),
        trunk=(0.932, 0.192, 0.126, 0.21),
    )
    cousin(
        "Auburn",
        "Ember",
        "Swift fox",
        "C07646 FFF5D9 4B3437 81502C FFDD9A 774838",
        ears=(0.562, 0.968, 0.313, 0.094, 0.094, 0.046, 0.062),
        head=(0.069, 0.539, 0.903, 0.851, 0.191),
        nose=0.799,
    )
    cousin(
        "Velvet",
        "Clover",
        "Castor rex",
        "8E4630 F5D4AF 4E3133 502F2A E6C5FF 824738",
        ears=(0.341, 0.503, 1.213),
        trunk=(0.923, 0.046, 0.203, 0),
    )
    cousin(
        "Olive",
        "Button",
        "Himalayan rabbit",
        "FAF8F0 FFFFFF 493C4A 594054 B5F2C9 77677A",
        ears=(0.473, 0.425, 1.352),
        head=(0.106, 0.556, 0.922, 0, 0),
    )
    cousin(
        "Russet",
        "Jun",
        "Deep red panda",
        "B63D22 FFEAD1 2D1920 75442F FFB48E 712D29",
        trunk=(1.029, 0.177, 0.093, 0.156),
    )
    cousin(
        "Sorrel",
        "Saffron",
        "Pale red panda",
        "E68B44 FFFAC5 663132 765833 FFD99D B35B39",
        trunk=(0.885, 0.069, 0.124, 0.13),
    )
    cousin(
        "Marsh",
        "Bandit",
        "Blond raccoon",
        "D2AE87 FFF2DC 785344 704433 F5D498 915F48",
        head=(0.112, 0.553, 1.034, 0.81, 0.204),
    )
    cousin(
        "Dusk",
        "Ash",
        "Black raccoon",
        "494651 E6DFD8 18151F 925D34 D1BCFA 554F68",
        trunk=(0.98, 0.128, 0.134, 0.14),
    )
    cousin(
        "Reed",
        "Brook",
        "Smooth-coated otter",
        "593E35 F4DBB1 342222 745040 C7EBA8 573D39",
        head=(0.105, 0.517, 1.045, 0.786, 0.265),
    )
    cousin(
        "Ripple",
        "Kelp",
        "Spotted-necked otter",
        "795042 EBD2B6 33212A 472434 A6D6FE 493637",
        head=(0.103, 0.486, 1.018, 0.791, 0.254),
    )
    cousin(
        "Taffy",
        "Churro",
        "Champagne ferret",
        "E5BD88 FFF3D7 B27342 6C3D34 FFD69E 915A44",
        head=(0.118, 0.522, 0.903, 0.791, 0.221),
    )
    cousin(
        "Smudge",
        "Noodle",
        "Black sable mitt ferret",
        "746258 FFF3DD 241D25 694632 CEB5FA 54454E",
        trunk=(0.767, 0.039, 0.042, 0),
    )
    return result


def coat(points, name, d):
    main, cream, dark, *_ = d.palette
    x, y, z = points.T.copy()
    a = np.abs(x)
    chest = smooth(0.032, -0.027, a + 0.19 * abs(z - 0.814) - 0.334) * smooth(0.32, 0.551, -y)
    sock = smooth(0.374, 0.278, z + 0.042 * np.cos(y * 5 + x))
    light = smooth(0.965, 0.619, z + 0.05 * np.sin(y * 5))
    rear = smooth(0.21, 0.588, y)
    top = smooth(0.55, 1.28, z)
    tone = blend(main, dark, 0.13 * top)
    if d.species in ("otter", "ferret"):
        tone = riverside.coat(points, name, d)
        if name == "Ripple":
            for cx, cz, rx, rz in [
                (0.181, 0.781, 0.081, 0.073),
                (-0.123, 0.892, 0.112, 0.076),
                (0.084, 1.002, 0.063, 0.087),
                (-0.156, 0.61, 0.047, 0.049),
            ]:
                tone = blend(tone, cream, spot(x, y, z, (cx, -0.69, cz), (rx, 0.31, rz)))
        if name == "Smudge":
            tone = blend(tone, cream, sock)
        if name == "Taffy":
            tone = blend(tone, cream, light * 0.49)
        return tone
    if d.species in ("redPanda", "raccoon"):
        tone = forest.coat(points, name, d)
        if name in ("Russet", "Marsh"):
            tone = blend(tone, cream, chest * smooth(0.61, 0.91, z))
        if name == "Sorrel":
            tone = blend(tone, dark, 0.4 * rear)
        if name == "Dusk":
            tone = blend(tone, cream, sock * 0.65)
        return tone
    if name == "Moss":
        stream = 19 * y + 3.1 * (1.2 - z) ** 2 * np.sign(y) + 2.4 * a
        strips = smooth(0.314, 0.925, np.cos(stream)) * smooth(0.39, 0.91, z)
        tone = blend(tone, dark, 0.713 * strips)
        tone = blend(tone, dark, 0.6 * smooth(0.34, 0.78, np.cos(31 * z - 0.4)) * smooth(0.97, 0.52, z))
        return blend(tone, cream, np.maximum(chest, sock))
    if name == "Pesto":
        # Van coats carry colour at the head and tail with the occasional hip spot.
        return blend(main, dark, 0.87 * spot(x, y, z, (-0.298, 0.511, 1.229), (0.19, 0.24, 0.23)))
    if name in ("Copper", "Brie"):
        if name == "Copper":
            saddle = smooth(0.83, 0.921, z + 0.18 * np.cos(2 * y - 1.1)) * smooth(-0.376, -0.1, y)
            tone = blend(tone, dark, saddle)
        else:
            tone = blend(tone, dark, 0.61 * top * smooth(-0.33, 0.67, y))
        ruche = smooth(-0.14, -0.25, y + 0.05 * np.cos(13 * z - 7 * x)) if name == "Brie" else chest
        return blend(tone, cream, np.maximum(ruche, np.maximum(light * 0.62, sock)))
    if name in ("Comet", "Auburn"):
        cape = smooth(0.718, 1.14, z)
        tone = blend(tone, dark, 0.35 * cape)
        tone = blend(tone, cream, np.maximum(light * 0.94, chest))
        return blend(
            tone, dark, smooth(0.687, 0.46, z + 0.107 * rear) * (1 if name == "Comet" else 0.77)
        )
    if name in ("Olive", "Velvet"):
        tone = blend(tone, cream, light * 0.61)
        return blend(tone, dark if name == "Olive" else cream, smooth(0.512, 0.29, z))
    if d.species == "wolf":
        mantle = smooth(0.71, 1.27, z + 0.087 * np.sin(4 * y)) * (0.52 + 0.37 * forest.ticking(x, y, z))
        tone = blend(main, dark, mantle)
        return blend(tone, cream, np.maximum(0.959 * chest, np.maximum(light * 0.88, sock)))
    if d.species == "skunk":
        trail = 0.108 + 0.186 * smooth(-0.56, 0.072, y) - 0.128 * rear
        bands = smooth(0.03, -0.019, np.abs(a - trail) - 0.101 - 0.011 * np.sin(21 * y))
        bands *= smooth(0.78, 0.94, z) * smooth(-0.61, -0.31, y)
        if name == "Petal":
            bands *= smooth(-0.267, 0.382, np.cos(8.7 * y + 3 * x))
            bands = np.maximum(bands, spot(a, y, z, (0.42, 0.31, 0.832), (0.24, 0.162, 0.129)))
        if name == "Mallow":
            bands = np.maximum(
                bands, smooth(1.012, 1.127, z - 0.063 * np.cos(y * 4)) * smooth(-0.612, -0.417, y)
            )
        return blend(tone, cream, bands)
    if d.species == "squirrel":
        tone = blend(main, cream, np.maximum(0.79 * light, chest))
        return blend(tone, dark, 0.24 * top * forest.ticking(x, y, z) + 0.51 * sock)
    if d.species == "bear":
        shoulder = smooth(0.28, 0.92, z) * smooth(-0.22, 0.61, -y)
        points[:, 2] += 0.071 * shoulder * smooth(0.927, 1.28, z)
        tone = blend(tone, dark, 0.26 * smooth(0.719, 0.288, z))
        if name == "Berry":
            crescent = smooth(0.043, -0.04, np.abs(z - 0.772 - 0.48 * a) - 0.072) * chest
            return blend(tone, cream, crescent)
        return blend(tone, cream, 0.22 * light)
    # Compact, pear-shaped bodies. Do not move toes or paw pads.
    raised = smooth(0.275, 0.81, z)
    points[:, 1] -= 0.045 * y * raised
    points[:, 2] -= 0.037 * raised
    points[:, 0] *= 1 + 0.027 * raised * smooth(0.892, 0.55, z)
    if name == "Fudge":
        points[:, 0] *= 1 + 0.033 * raised * np.sin(21 * y + 7 * x) * np.cos(14 * z - 3 * x)
    if name == "Wisp":
        points[:, 0] *= 1 + 0.15 * smooth(0.853, 0.506, z) * raised
        points[:, 2] -= 0.081 * smooth(0.917, 0.63, z) * raised
    if name == "Sesame":
        return blend(tone, dark, 0.61 * smooth(0.138, 0.04, a) * top)
    if name == "Crumble":
        tone = blend(main, dark, smooth(0.22, 0.28, y + 0.15 * x + 0.1 * np.sin(5 * z)))
        return blend(
            tone, cream, smooth(0.221, 0.112, np.abs(y + 0.133 - 0.117 * x + 0.096 * np.cos(5 * z)))
        )
    if name == "Boba":
        return blend(
            tone, cream, np.maximum(light, smooth(0.284, 0.211, abs(y) - 0.065 * np.sin(z * 6)))
        )
    return blend(tone, cream, np.maximum(chest, smooth(0.84, 0.704, z + 0.05 * np.sin(y * 8))))


def face(q, name, d):
    main, cream, dark, *_ = d.palette
    x, y, z = q.T
    a = np.abs(x)
    front = smooth(-0.025, -0.453, y)
    ears = smooth(0.264, 0.544, z) * smooth(0.088, 0.363, a)
    blaze = smooth(0.072, -0.008, a - 0.069 + 0.123 * z)
    jowl = smooth(0.04, -0.039, z + 0.142 - 0.192 * a)
    brow = smooth(0.096, 0.163, z) * front
    cheek = spot(a, y, z, (0.461, -0.35, -0.169), (0.23, 0.209, 0.147))
    tint = rgb("ED937F")
    tone = blend(main, dark, 0.113 * smooth(0.121, 0.623, z))
    if d.species in ("otter", "ferret"):
        tone = riverside.face(q, name, d)
        if name in ("Taffy", "Smudge"):
            tone = blend(tone, cream, blaze * front)
        if name == "Reed":
            tone = blend(tone, cream, 0.42 * cheek)
        return tone
    if d.species in ("redPanda", "raccoon"):
        tone = forest.face(q, name, d)
        if name in ("Sorrel", "Marsh"):
            tone = blend(tone, cream, 0.33 * blaze * front)
        if name == "Dusk":
            tone = blend(tone, dark, 0.44 * ears)
        return tone
    if name == "Moss":
        stripes = np.maximum(smooth(0.041, 0.01, abs(a - 0.124 - 0.13 * z)), smooth(0.035, 0.008, a))
        tone = blend(tone, dark, brow * stripes)
        for rise in (0.0, 0.114):
            tone = blend(
                tone,
                dark,
                0.85
                * smooth(0.059, 0.01, abs(z + 0.208 - 0.193 * a - rise))
                * smooth(0.298, 0.501, a)
                * front,
            )
        tone = blend(tone, cream, jowl * 0.941)
    elif name == "Pesto":
        patch = smooth(0.05, -0.027, np.maximum(0.057 - a + 0.1 * z, -z + 0.035 + 0.063 * np.cos(6 * a)))
        tone = blend(main, dark, np.maximum(ears, patch * smooth(0.294, -0.123, y)))
    elif d.species in ("dog", "wolf", "fox"):
        if d.species == "wolf":
            hood = smooth(-0.026, 0.035, z - 0.08 + 0.174 * np.cos(7 * a))
            tone = blend(main, dark, 0.748 * hood)
            tone = blend(
                tone, cream, np.maximum(jowl, smooth(0.02, -0.032, z + 0.31 - 0.56 * a) * front)
            )
            tone = blend(
                tone, cream, 0.65 * spot(a, y, z, (0.274, -0.517, 0.192), (0.126, 0.238, 0.046))
            )
        else:
            split = 0.194 - 0.79 * np.maximum(z + 0.349, 0) ** 1.3
            badge = smooth(0.053, -0.034, a - np.maximum(0.046, split)) * front
            if name in ("Brie", "Copper", "Comet"):
                tone = blend(tone, cream, np.maximum(badge, blaze * smooth(0.416, 0.312, z) * front))
            if name == "Auburn":
                tone = blend(
                    tone, dark, 0.8 * spot(a, y, z, (0.08, -0.701, -0.21), (0.107, 0.225, 0.073))
                )
            if name == "Brie":
                tone = blend(tone, dark, smooth(0.433, 0.577, a) * 0.285)
            tone = blend(tone, cream, jowl * front)
    elif d.species == "rabbit":
        u, r = rabbit_ear(
            a, y, z, np.where(x > 0, d.ears[0], d.ears[1]), np.where(x > 0, 0.054, 0.028), d.ears[-1]
        )
        cap = smooth(0.375, 0.76, z) * smooth(0.069, 0.179, a)
        if name == "Olive":
            nose = smooth(0.043, -0.037, np.hypot(a, (z + 0.205) * 1.33) - 0.159) * front
            tone = blend(tone, dark, np.maximum(cap, nose))
        else:
            tone = blend(tone, cream, 0.85 * jowl)
        return blend(tone, tint, smooth(-0.06, 0.19, r) * cap * smooth(0.008, -0.082, y))
    elif d.species == "squirrel":
        # Warm cheek bib and two pale scallops above the eyes.
        eyebrow = (
            smooth(0.061, 0.012, abs(z - 0.191 + 0.852 * (a - 0.315) ** 2))
            * front
            * smooth(0.189, 0.281, a)
        )
        tone = blend(tone, cream, np.maximum(eyebrow * 0.72, np.maximum(jowl, 0.78 * cheek)))
        tone = blend(tone, dark, smooth(0.538, 0.826, z))
    elif d.species == "skunk":
        blaze = smooth(0.037, -0.016, a - 0.044 - 0.237 * np.maximum(0, z - 0.051))
        if name == "Petal":
            blaze = np.maximum(blaze, smooth(0.063, 0.036, np.hypot(a - 0.352, z - 0.175)) * front)
        if name == "Mallow":
            blaze = np.maximum(blaze, smooth(0.325, 0.452, z))
        tone = blend(
            tone,
            cream,
            np.maximum(blaze * front, 0.908 * smooth(-0.108, 0.102, y) * smooth(0.01, 0.26, z)),
        )
    elif d.species == "bear":
        chin = np.hypot(x, (z + 0.258) * 1.24)
        tone = blend(tone, cream, smooth(0.361, 0.276, chin) * front)
        if name != "Bjorn":
            tone = blend(tone, cream, 0.52 * spot(a, y, z, (0.301, -0.536, 0.16), (0.106, 0.191, 0.062)))
    elif d.species == "hamster":
        if name == "Boba":
            hood = spot(a, y, z, (0.289, -0.525, 0.053), (0.258, 0.413, 0.264))
            tone = blend(cream, main, np.maximum(hood, ears))
        else:
            tone = blend(tone, cream, np.maximum(jowl, np.maximum(cheek, 0.641 * blaze * front)))
            if name == "Nibbles":
                tone = blend(
                    tone, dark, 0.409 * spot(a, y, z, (0.552, -0.263, 0.042), (0.069, 0.314, 0.165))
                )
            if name == "Sesame":
                tone = blend(tone, dark, 0.409 * blaze * smooth(0.053, 0.35, z))
    else:
        if name == "Crumble":
            tone = blend(main, dark, smooth(-0.145, 0.131, x + z * 0.119))
        if name == "Fudge":
            tone = blend(tone, dark, 0.36 * smooth(0.24, 0.557, a))
        if name == "Wisp":
            tone = blend(tone, cream, smooth(0.104, 0.237, z - 0.198 * np.sin(7 * a)))
        mask = smooth(0.053, -0.036, a - 0.124 + 0.214 * z - 0.038 * np.cos(7 * z))
        tone = blend(tone, cream, front * np.maximum(jowl, mask))
    if d.silhouette in ("squirrel", "tuft", "skunk", "hamster", "cavy", "bear"):
        _, r, v, w = bowl(a, y, z, d.ears, False)
        tone = blend(tone, dark if d.species != "hamster" else main, smooth(1.1, 0.9, r) * ears * 0.62)
        shade = rgb("956156") if d.species in ("skunk", "squirrel", "bear") else tint
        tone = blend(
            tone, shade, smooth(0.817, 0.48, r) * smooth(0.014, -0.072, v) * smooth(0.164, 0.371, z)
        )
        return tone
    if d.ears:
        tx, top, base, point, bulge, lean, bend = d.ears
        h = np.clip((z - 0.235) / (top - 0.235), 0, 1)
        mid = 0.31 + (tx - 0.31) * h + lean * np.sin(h * np.pi)
        cap = smooth(0.291, 0.663, z) * smooth(0.145, 0.305, a)
        radius = base + (point - base) * h + 4 * bulge * h * (1 - h)
        tone = blend(tone, dark, cap * (0.63 if d.species == "wolf" else 0.29))
        inner = (
            smooth(0.79, 0.48, abs(a - mid) / radius)
            * smooth(0.413, 0.583, z)
            * smooth(top, top - 0.13, z)
            * smooth(0.013, -0.074, y)
        )
        tone = blend(tone, cream if d.species == "wolf" else tint, inner)
    return tone


def tail(t, name, d):
    main, cream, dark, *_ = d.palette
    if d.species in ("otter", "ferret"):
        return riverside.tail(t, name, d)
    if d.species in ("redPanda", "raccoon"):
        return forest.brush(t, name, d)
    if d.species == "skunk":
        # Twenty-four evenly spaced samples around the transported sweep.
        # Two jagged, tapered white paths stay anchored as the tail waves.
        angle = 2 * np.pi * ((np.arange(len(t)) - 1) % 24) / 24
        spread = np.abs(np.cos(angle + 0.38 + 0.25 * np.sin(4 * t)))
        ridge = smooth(0.536, 0.788, spread + 0.029 * np.sin(t * 21 + angle * 2))
        edge = smooth(0.13, 0.31, t) * smooth(0.93, 0.66, t)
        if name == "Petal":
            ridge *= smooth(-0.73, 0.5, np.cos(t * 19 + 2 * angle))
        if name == "Mallow":
            ridge = np.sqrt(ridge)
        return blend(main, cream, np.maximum(edge * ridge, smooth(0.63, 0.925, t)))
    if d.species == "squirrel":
        return blend(main, cream, 0.166 * smooth(0.181, 0.612, t) + 0.65 * smooth(0.786, 0.973, t))
    if name == "Moss":
        return blend(
            main, dark, np.maximum(smooth(0.688, 0.892, np.cos(27 * t)), smooth(0.863, 0.932, t))
        )
    if name == "Pesto":
        return blend(dark, rgb("DF884E"), 0.511 * smooth(-0.16, 0.64, np.sin(34 * t)))
    if name in ("Copper", "Brie", "Comet"):
        return blend(main, cream, smooth(0.62, 0.77, t))
    if name in ("Auburn", "Timber", "Nova", "Olive", "Tundra"):
        return blend(main, dark, smooth(0.59, 0.893, t))
    if name == "Velvet":
        return blend(main, cream, smooth(0.166, 0.285, t))
    return blend(main, dark, 0.247 * t)
