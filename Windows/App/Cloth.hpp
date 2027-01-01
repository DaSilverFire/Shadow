#pragma once
// What clothes, scarves, markings and all the rest look like: a part of the shader in Studio.cpp.
// Made by script/wardrobe.py from what the Mac app has, for both to have the same. Change it there.
namespace win {
constexpr char cloth[] = R"(
float3 rgb24(uint code) {
    return float3((code >> 16) & 255, (code >> 8) & 255, code & 255) / 255.0;
}
float stroke(float value, float halfWidth) {
    float aa = clamp(fwidth(value) * 0.57, 0.001, 0.034);
    return 1 - smoothstep(halfWidth - aa, halfWidth + aa, abs(value));
}
// Cut the cloth in rest space, so it follows the fur exactly as the
// shoulders and paws move. The seam follows the lower at of the scarf.
float3 fabric(float3 base, float3 at, float3 normal, uint choice) {
    float3 dye = float3((choice >> 24) & 255, (choice >> 16) & 255, (choice >> 8) & 255) / 255;
    uint kind = choice & 15, pattern = (choice >> 4) & 15;
    float slope = at.z - 0.774 - 0.73 * (at.y + 0.93) - 0.17 * at.x * at.x;
    float drape = kind == 2 ? 0.30 * saturate(1 - abs(at.x) / 0.42) * smoothstep(0.56, 0.76, -at.y) : 0;
    float width = kind == 2 ? 0.105 : kind == 4 ? 0.139 : 0.079;
    float hem = min(width - slope, slope + width + drape);
    float aa = clamp(fwidth(hem), 0.003, 0.04);
    float3 cloth = dye * (0.77 + 0.24 * saturate(dot(normal, float3(-0.42, 0.57, 0.73)) + 0.41));
    float stitch = 0;
    if (pattern == 1) stitch = 1 - smoothstep(0.006, 0.012 + aa * 0.65, abs(hem - 0.039));
    if (pattern == 2) {
        // Twenty in a row around the neck, and every other row between them.
        // The chest leans away under the chin, which would press them flat.
        // So the distance to the middle of a dot is measured the way it is seen.
        float2 from = float2(at.x, -0.5 - at.y);
        float2 on = float2(atan2(from.x, from.y) * 3.1831, slope * 4.2 + 0.5);
        float2 off = frac(float2(on.x + floor(on.y) * 0.5, on.y)) - 0.5;
        float3 p = ddx(at), q = ddy(at);
        float3 across = 3.1831 * float3(from.y, from.x, 0) / (dot(from, from) + 1e-6);
        float3 down = 4.2 * float3(-0.34 * at.x, -0.73, 1);
        float2 a = float2(dot(p, across), dot(p, down)), b = float2(dot(q, across), dot(q, down));
        float2 away = float2(off.x * b.y - off.y * b.x, off.y * a.x - off.x * a.y) / (abs(a.x * b.y - a.y * b.x) + 1e-9);
        float e = dot(p, p), f = dot(p, q), g = dot(q, q);
        float pixel = sqrt(max(1e-9, 0.5 * (e + g - sqrt((e - g) * (e - g) + 4 * f * f))));
        stitch = 1 - smoothstep(0.024 - pixel * 0.5, 0.024 + pixel * 0.7, length(away) * pixel);
    }
    if (pattern >= 3) {
        float along = atan2(at.x, -0.5 - at.y);
        if (pattern == 3) {
            float a = smoothstep(-0.08, 0.11, sin(12 * along));
            float b = smoothstep(-0.10, 0.10, sin(39 * slope));
            cloth *= 0.63 + 0.37 * a;
            stitch = 0.55 * b + 0.32 * a * b;
        } else {
            float zig = abs(frac(along * 1.91) - 0.5) * 0.21;
            stitch = 1 - smoothstep(0.018, 0.029 + aa, abs(slope + zig - 0.049));
        }
    }
    cloth = lerp(cloth, float3(1, 0.963, 0.845), 0.88 * stitch);
    cloth *= 0.8 + 0.20 * smoothstep(0.00, 0.039, hem);
    return lerp(base, cloth, smoothstep(-aa * 0.5, aa * 0.5, hem));
}
float3 marking(float3 fur, float3 p, float3 n, uint choice) {
    uint part = (choice >> 4) & 15, kind = choice & 15;
    float x = abs(p.x), y = p.y, z = p.z;
    float amount = 0;
    if (kind == 1) {
        if (part == 0) amount = 1 - smoothstep(0.303, 0.331, z + 0.048 * sin(8 * p.x + 4 * y));
        if (part == 1) amount = smoothstep(2.045, 2.078, z);
    } else if (kind == 2) {
        if (part == 2) {
            float width = 0.072 + 0.228 * saturate((1.41 - z) * 4.1) + 0.034 * sin(z * 8.1);
            amount = (1 - smoothstep(width - 0.014, width + 0.014, x)) * smoothstep(0.86, 1, -y)
                   *(1 - smoothstep(1.69, 1.81, z));
        }
        if (part == 0) amount = smoothstep(0.62, 0.82, -y) * (1 - smoothstep(0.19, 0.28, x));
    } else {
        float2 uv = float2(y, z) * float2(2.5, 2.2);
        uv.x += 0.38 * floor(uv.y);
        float a = length((frac(uv + 0.3) - 0.5) * float2(1, 1.19));
        if (part == 0) amount = (1 - smoothstep(0.21, 0.25, a)) * smoothstep(0.26, 0.40, x);
        if (part == 2) amount = (1 - smoothstep(0.112, 0.145, length(float2(x - 0.36, z - 1.2)))) * smoothstep(0.91, 1.16, -y);
        if (part == 1) amount = smoothstep(0.13, 0.25, sin((z + y * 0.43) * 16));
    }
    float lit = 0.81 + 0.2 * saturate(dot(n, float3(-0.38, 0.61, 0.67)) + 0.23);
    return lerp(fur, rgb24(choice >> 8) * lit, amount);
}
// Pattern pieces are laid out on the rest mesh. The neck, torso
// and sleeves follow exactly the same weighted joints as the fur.
float3 clothes(float3 fur, float3 p, float3 n, uint choice) {
    uint cut = choice & 255;
    float3 dye = rgb24(choice >> 8);
    float3 milk = float3(1, 0.966, 0.866), accent = float3(0.93, 0.205, 0.235);
    float x = abs(p.x), y = p.y, z = p.z;
    float chest = smoothstep(0.26, 0.53, -y);
    float cuff = z - (cut == 5 ? 0.445 : 0.392);
    float end = 0.45 - y + 0.102 * (z - 0.9);
    float side = smoothstep(0.18, 0.42, y);
    float lower = lerp(cuff, z - 0.71, side);
    float hem = min(lower, end);
    float seam = z - 0.785 - 0.73 * (y + 0.93) - 0.17 * x * x;
    float neck = -seam + 0.135;
    float edge = min(hem, neck);
    float aa = clamp(fwidth(edge), 0.003, 0.032);
    float3 c = dye;
    float rib = stroke(hem - 0.049, 0.012);
    float front = smoothstep(0.60, 0.87, -y);
    float sleeve = 1 - smoothstep(0.70, 0.91, z - 0.06 * front);
    if (cut == 1) {
        float courses = -y + z * 0.50;
        float stripe = sin(20 * courses + 0.8);
        c = lerp(dye, milk, 0.91 * smoothstep(0.38, 0.57, stripe));
        c = lerp(c, dye * 0.85, 1 - smoothstep(0.09, 0.113, edge));
        c *= 0.97 + 0.03 * cos(x * 89 + z * 6) * cos(y * 74);
    } else if (cut == 2) {
        c = lerp(dye, milk, sleeve);
        c = lerp(c, dye, 1 - smoothstep(0.095, 0.113, edge));
        c = lerp(c, milk, max(rib, stroke(neck - 0.064, 0.014)));
        c = lerp(c, milk, front * stroke(x, 0.028));
        float badge = length(float2(p.x + 0.215, z - 0.716));
        c = lerp(c, milk, (1 - smoothstep(0.084, 0.101, badge)) * front);
    } else if (cut == 3) {
        float strap = stroke(x - 0.23, 0.059);
        float bib = (1 - smoothstep(0.26, 0.29, x)) * front * (1 - smoothstep(0.73, 0.75, z));
        float trousers = smoothstep(-0.042, 0.008, y);
        float denim = max(max(trousers, bib), strap * smoothstep(0.70, 0.83, z));
        c = lerp(milk, dye, denim);
        c = lerp(c, milk, 0.7 * stroke(y - 0.109, 0.009) * denim);
        c = lerp(c, float3(1, 0.73, 0.18), front * (1 - smoothstep(0.031, 0.049, length(float2(x - 0.226, z - 0.746)))));
    } else if (cut == 4) {
        float band = sin(26 * (z * 0.65 - y * 0.78));
        c = lerp(milk, dye, smoothstep(0.05, 0.28, band));
        float collar = neck - 0.24 - 0.16 * front * saturate(1 - x * 2.8);
        c = lerp(c, dye, 1 - smoothstep(-0.01, 0.012, collar));
        c = lerp(c, milk, stroke(collar + 0.05, 0.013));
        c = lerp(c, accent, front * stroke(x, 0.066) * (1 - smoothstep(0.76, 0.93, z)));
    } else if (cut == 5) {
        c = lerp(dye, dye * 0.64, front * stroke(x, 0.018));
        c = lerp(c, milk, max(stroke(end - 0.13, 0.045), stroke(cuff - 0.10, 0.027) * chest));
        float stud = length(float2(p.x - 0.049, (frac((z + 0.027) * 6) - 0.5) / 6));
        c = lerp(c, float3(0.18, 0.16, 0.24), front * (1 - smoothstep(0.022, 0.037, stud)));
    } else if (cut == 6) {
        float bib = x - 0.48 * (z - 0.441);
        c = lerp(dye, milk, front * (1 - smoothstep(-0.01, 0.01, bib)));
        c = lerp(c, dye * 1.58, front * stroke(bib - 0.05, 0.039));
        c = lerp(c, milk, max(stroke(cuff - 0.044, 0.032) * chest, stroke(end - 0.06, 0.013)));
        float button = length(float2(p.x, (frac((z + 0.015) * 8) - 0.5) / 8));
        c = lerp(c, float3(0.98, 0.63, 0.18), front * (1 - smoothstep(0.021, 0.034, button)));
    } else if (cut == 7) {
        float band = sin(17 * (y - 0.28 * z) + 0.83);
        c = lerp(dye, float3(0.155, 0.117, 0.155), smoothstep(-0.18, 0.19, band));
        c = lerp(c, dye, 1 - smoothstep(0.092, 0.11, edge));
        c = lerp(c, milk, max(rib, stroke(neck - 0.048, 0.014)));
    } else if (cut == 8) {
        float2 q = float2((y - 0.28 * z) * 3.38, (z + x * 0.81) * 3.21);
        float2 f = frac(q + float2(0.5 * floor(q.y), 0)) - 0.5;
        float r = length(f);
        float radius = 0.24 + 0.079 * cos(5 * atan2(f.x, f.y));
        float stars = 1 - smoothstep(radius - 0.013, radius + 0.041, r);
        c = lerp(dye, lerp(milk, float3(1, 0.81, 0.39), step(1, fmod(abs(floor(q.y)), 2))), stars);
        c = lerp(c, milk, max(stroke(neck - 0.045, 0.022), stroke(hem - 0.046, 0.024)));
    } else if (cut == 9) {
        float2 at = float2((y - 0.28 * z) * 2.55, (z + 0.45 * x) * 3.3);
        float2 diamond = abs(frac(at) - 0.5);
        float k = diamond.x + diamond.y;
        c = lerp(dye * 0.68, lerp(dye, milk, 0.54), smoothstep(0.48, 0.52, k));
        c = lerp(c, milk, stroke(abs(diamond.x - diamond.y), 0.023));
        c = lerp(c, milk, sleeve);
        c = lerp(c, dye, 1 - smoothstep(0.072, 0.094, edge));
    } else if (cut == 10) {
        float belt = y - 0.31 * z + 0.45;
        c = lerp(dye, dye * 0.46, max(stroke(belt, 0.049), front * stroke(x, 0.035)));
        float flap = max(abs(y - 0.103) - 0.151, abs(z - 0.942) - 0.107);
        c = lerp(c, dye * 0.72, 1 - smoothstep(-0.005, 0.013, flap));
        c = lerp(c, milk, stroke(flap + 0.023, 0.008));
        c = lerp(c, float3(1, 0.775, 0.22), 1 - smoothstep(0.023, 0.042, length(float2(y - 0.103, z - 0.942))));
        c = lerp(c, milk, stroke(hem - 0.06, 0.013));
    } else if (cut == 11) {
        float a = smoothstep(-0.22, 0.22, sin(34 * (y - 0.31 * z)));
        float b = smoothstep(-0.22, 0.22, sin(34 * (z + x * 0.56)));
        c = lerp(dye, milk, 0.5 * (a + b));
        c = lerp(c, dye, 1 - smoothstep(0.072, 0.092, edge));
        c = lerp(c, milk, max(rib, stroke(neck - 0.038, 0.011)));
    } else if (cut == 12 || cut == 14) {
        float trim = 1 - smoothstep(0.088, 0.112, hem);
        float band = y - 0.25 * z + 0.22;
        float buckle = max(abs(band) - 0.066, abs(z - 1.023) - 0.087);
        if (cut == 12) {
            c = lerp(dye, milk, max(trim, max(front * stroke(x, 0.077), 1 - smoothstep(0.108, 0.144, neck))));
        } else {
            float points = neck - 0.209 - 0.102 * cos(29 * x + 18 * y);
            c = lerp(dye, accent, max(trim, 1 - smoothstep(-0.014, 0.012, points)));
            c = lerp(c, float3(1, 0.74, 0.21), stroke(points, 0.014));
        }
        c = lerp(c, float3(0.17, 0.102, 0.135), stroke(band, 0.082));
        c = lerp(c, float3(1, 0.72, 0.115), stroke(buckle, 0.022));
        float button = length(float2(p.x, (frac(z * 7) - 0.5) / 7));
        c = lerp(c, float3(1, 0.69, 0.163), front * (1 - smoothstep(0.027, 0.042, button)));
    } else if (cut == 13) {
        float u = 0.32 * z - y, v = z + 0.48 * x;
        float2 tile = frac(float2(u * 3.1, v * 2.66)) - 0.5;
        float a = atan2(tile.y, tile.x);
        float f = length(tile);
        float star = stroke(f * sin(3 * a), 0.045) * (1 - smoothstep(0.31, 0.37, f));
        float tips = stroke(f - 0.22, 0.023) * stroke(f * sin(3 * a), 0.088);
        c = lerp(dye, milk, max(tips, star));
        c = lerp(c, dye, 1 - smoothstep(0.12, 0.16, edge));
        c = lerp(c, milk, max(stroke(edge - 0.047, 0.020), stroke(edge - 0.116, 0.011)));
    } else if (cut == 15) {
        c = lerp(dye, float3(0.23, 0.43, 0.64), stroke(hem - 0.074, 0.032));
        float coal = length(float2(p.x, (frac((z + 0.04) * 5.7) - 0.5) / 5.7));
        c = lerp(c, float3(0.12, 0.105, 0.153), front * (1 - smoothstep(0.048, 0.062, coal)));
    } else if (cut == 16) {
        float icing = stroke(edge - 0.071 - 0.023 * sin(46 * (x + y)), 0.033);
        c = lerp(dye, milk, max(icing, stroke(y - 0.28 * z + 0.53 + 0.036 * cos(27 * x + 21 * z), 0.023)));
        float sweet = length(float2(p.x, (frac((z + 0.04) * 5.7) - 0.5) / 5.7));
        float3 candy = z > 0.714 ? accent:z > 0.532 ? float3(0.13, 0.76, 0.69):float3(1, 0.75, 0.19);
        c = lerp(c, candy, front * (1 - smoothstep(0.049, 0.064, sweet)));
    } else if (cut == 17) {
        float turn = 3.28 * (y - 0.28 * z + 0.061 * cos(11 * x + 8 * z));
        float strand = frac(turn) - 0.5;
        float along = 5.8 * (z + 0.62 * x);
        float bulb = length(float2(strand, 0.56 * (frac(along) - 0.5)));
        c = lerp(dye, milk, stroke(strand, 0.049));
        float tone = fmod(abs(floor(along) + floor(turn)), 3);
        float3 light = tone < 1 ? float3(1, 0.8, 0.14):tone < 2 ? float3(1, 0.16, 0.24):float3(0.46, 0.88, 1);
        c = lerp(c, light, 1 - smoothstep(0.112, 0.147, bulb));
        c = lerp(c, float3(1, 0.8, 0.17), stroke(edge - 0.041, 0.021));
    } else if (cut == 18) {
        // Cafe apron with a bib, two straps and a tied waist.
        float weft = smoothstep(0.05, 0.33, cos(23 * (z - 0.31 * y)));
        c = lerp(milk, lerp(dye, milk, 0.69), weft);
        float stripe = stroke(x - 0.222, 0.042) * smoothstep(0.72, 0.82, z);
        float bib = max((1 - smoothstep(0.254, 0.271, x)) * chest,
                      (1 - smoothstep(0.69, 0.72, z)) * chest);
        float band = stroke(y - 0.24 * z + 0.251, 0.068);
        c = lerp(c, dye, max(max(stripe, bib), band));
        c = lerp(c, milk, stroke(z - 0.595 + 0.4 * x * x, 0.017) * bib);
        float button = length(float2(x - 0.215, z - 0.761));
        c = lerp(c, float3(1, 0.70, 0.15), front * (1 - smoothstep(0.03, 0.044, button)));
    } else if (cut == 19) {
        // Diagonal courier sash, bound seams and brass buttons.
        c = lerp(dye, dye * 0.69, stroke(p.x, 0.016) * front);
        c = lerp(c, milk, stroke(hem - 0.067, 0.023));
        float button = length(float2(p.x + 0.048, (frac((z - 0.02) * 6) - 0.5) / 6));
        c = lerp(c, float3(1, 0.77, 0.28), front * (1 - smoothstep(0.022, 0.037, button)));
        float strap = stroke(z - 0.76 + p.x * 0.78 - 0.088 * y, 0.086);
        c = lerp(c, float3(0.63, 0.285, 0.122), strap);
        c = lerp(c, float3(1, 0.788, 0.46), stroke(abs(z - 0.76 + p.x * 0.78 - 0.088 * y) - 0.065, 0.007));
    } else if (cut == 20) {
        float u = (p.x + 1.35 * y) * 8.2;
        float j = floor(u);
        float bar = 1 - smoothstep(0.24, 0.34, abs(frac(u) - 0.5));
        float peak = 0.78 + 0.193 * cos(j * 5.16) + 0.079 * cos(j * 2.93);
        bar *= smoothstep(0.546, 0.568, z) * (1 - smoothstep(peak, peak + 0.026, z));
        float3 neon = lerp(float3(0.225, 0.898, 0.978), float3(1, 0.229, 0.532), saturate((z - 0.55) * 2.75));
        c = lerp(dye, neon, bar);
        c = lerp(c, milk, stroke(hem - 0.053, 0.013));
        c = lerp(c, float3(1, 0.333, 0.51), stroke(hem - 0.092, 0.014));
    } else if (cut == 21 || cut == 22) {
        // Project on the three local planes of the unposed skin.
        // A flower on the flank should stay round even in profile.
        float3 axes = abs(cross(ddx(p), ddy(p)));
        axes /= max(0.00000001, max(axes.x, max(axes.y, axes.z)));
        axes *= axes;
        axes *= axes;
        axes *= axes;
        axes /= max(0.00001, axes.x + axes.y + axes.z);
        float3 ground = cut == 21 ? dye : dye * (0.84 + 0.151 * cos(10 * (p.x - 0.93 * y) + z * 4));
        c = ground;
        for (int k = 0;k < 3;++k) {
            float2 uv = (k == 0 ? p.yz : k == 1 ? p.xz : p.xy) * 3.14 + float2(0.13, 0.37);
            uv.x += 0.50 * floor(uv.y);
            float2 a = frac(uv) - 0.5;
            float r = length(a);
            float aaPrint = clamp(0.59 * fwidth(r), 0.036, 0.148);
            float3 swatch;
            if (cut == 21) {
                float petals = 0.215 + 0.065 * cos(5 * atan2(a.y, a.x));
                float3 ivory = lerp(milk, float3(1, 0.618, 0.70), step(0, cos(floor(uv.x) * 7 + floor(uv.y) * 2)));
                swatch = lerp(ground, ivory, 1 - smoothstep(petals - aaPrint, petals + aaPrint, r));
                swatch = lerp(swatch, float3(1, 0.695, 0.10), 1 - smoothstep(0.069, 0.119, r));
            } else {
                float star = 0.25 - 0.515 * sqrt(abs(a.x * a.y));
                swatch = lerp(ground, milk, 1 - smoothstep(star - aaPrint, star + aaPrint, r));
            }
            c += (swatch - ground) * axes[k];
        }
        if (cut == 21) {
            c = lerp(c, milk, stroke(edge - 0.046, 0.024));
        } else {
            float trail = z - 0.826 + 0.50 * p.x + 0.224 * cos(2 * y);
            c = lerp(c, float3(0.92, 0.48, 0.929), stroke(trail + 0.058, 0.019));
            c = lerp(c, float3(1, 0.764, 0.25), stroke(trail, 0.039));
            c = lerp(c, milk, stroke(hem - 0.043, 0.017));
        }
    } else if (cut == 23) {
        float ribbing = cos(34 * (z - 0.43 * y - 0.131 * x * x));
        c = dye * (0.901 + 0.092 * ribbing);
        c = lerp(c, dye * 0.60, 1 - smoothstep(-0.96, -0.73, ribbing));
        c = lerp(c, float3(0.157, 0.24, 0.274), 1 - smoothstep(0.113, 0.137, edge));
        c = lerp(c, milk, max(front * stroke(x, 0.02), stroke(edge - 0.068, 0.014)));
    } else if (cut == 24) {
        // Satin dinner jacket. Folded ink lapels edged in gold, an
        // ivory shirt and double piping that follows the sleeve cut.
        float3 velvet = float3(0.10, 0.066, 0.184);
        float3 foil = float3(1, 0.84, 0.38);
        float fold = 0.5 + 0.5 * cos(15 * (p.x + 0.55 * y - 0.33 * z));
        float sheen = pow(saturate(dot(n, float3(-0.24, 0.38, 0.885))), 9);
        c = lerp(dye * (0.83 + 0.16 * fold), milk, 0.36 * sheen);
        float bib = x - 0.51 * (z - 0.476);
        float notch = smoothstep(0.70, 0.73, z) * (1 - smoothstep(0.73, 0.788, z));
        float lapel = bib - 0.099 + 0.053 * notch;
        c = lerp(c, velvet, front * (1 - smoothstep(-0.014, 0.014, lapel)));
        c = lerp(c, foil, front * stroke(lapel, 0.012));
        c = lerp(c, milk, front * (1 - smoothstep(-0.017, 0.015, bib)));
        float stud = length(float2(p.x, frac((z - 0.012) * 8) * 0.125 - 0.0625));
        c = lerp(c, velvet, (1 - smoothstep(0.014, 0.029, stud)) * front);
        c = lerp(c, velvet, max(1 - smoothstep(0.083, 0.102, hem), stroke(neck - 0.031, 0.028)));
        c = lerp(c, foil, max(stroke(hem - 0.041, 0.012), stroke(hem - 0.113, 0.01)));
        float2 facet = abs(frac(float2(4 * (y - 0.32 * z), 4 * (z + 0.25 * x))) - 0.5);
        float glint = 0.14 - facet.x - facet.y + 0.052 * abs(facet.x - facet.y);
        c = lerp(c, milk, 0.83 * smoothstep(-0.032, 0.04, glint) * (1 - front) * smoothstep(0.14, 0.2, edge));
    }
    float lit = saturate(dot(n, float3(-0.46, 0.60, 0.69)) * 0.68 + 0.36);
    c = (c * (0.68 + 0.36 * lit) + 0.09 * pow(saturate(1 - n.z), 2.5)) * (0.76 + 0.24 * smoothstep(0.0, 0.042, edge));
    if (cut == 5) c += 0.18 * pow(lit, 17);
    return lerp(fur, c, smoothstep(-aa * 0.5, aa * 0.5, edge));
}
// What a piece is dyed with. The numbers are those of Trim::Ink.
float3 pigmentOf(uint id, float3 n) {
    const float3 hat = rgb24(room.x);
    float3 pigment;
    switch (id) {
        case 0: pigment = colour.rgb; break;
        case 1: pigment = float3(1, 0.736, 0.258); break;
        case 2: pigment = hat; break;
        case 3: pigment = hat * 0.69; break;
        case 4: pigment = float3(1, 0.963, 0.849); break;
        case 5: pigment = float3(0.94, 0.19, 0.29); break;
        case 6: pigment = rgb24(room.y); break;
        case 7: pigment = rgb24(room.y) * 0.71; break;
        case 8: pigment = lerp(hat, float3(1, 1, 1), 0.23); break;
        case 9: pigment = float3(0.115, 0.086, 0.161); break;
        case 10: pigment = float3(0.30, 0.72, 0.21); break;
        case 11: pigment = float3(0.954, 0.705, 0.416); break;
        case 12: pigment = float3(1, 0.52, 0.64); break;
        case 13: pigment = float3(0.46, 0.86, 1); break;
        case 14: pigment = float3(0.71, 0.57, 0.99); break;
        case 15: pigment = float3(1, 0.441, 0.073); break;
        case 16: pigment = rgb24(extra.x); break;
        case 17: pigment = rgb24(extra.x) * 0.61; break;
        case 18: pigment = lerp(rgb24(extra.x), float3(1, 1, 1), 0.40); break;
        case 19: pigment = lerp(float3(0.075, 0.064, 0.152), float3(0.22, 0.27, 0.45), saturate(0.32 + 0.91 * n.y)); break;
        case 20: pigment = rgb24(extra.y); break;
        case 21: pigment = rgb24(extra.y) * 0.65; break;
        case 22: pigment = lerp(rgb24(extra.y), float3(1, 1, 1), 0.37); break;
        case 23: pigment = float3(0.145, 0.247, 0.592); break;
        case 24: pigment = float3(0.408, 0.196, 0.135); break;
        default: pigment = float3(1, 1, 1); break;
    }
    return pigment;
}
float glossOf(uint id) { return id == 19 ? 0.38 : id < 2 || id == 5 || id == 13 || id == 16 ? 0.22 : 0.056; }
)";
} // namespace win
