#!/usr/bin/env python3
"""What a pet can wear is drawn once, for the Mac, and this makes the same of it for Windows: the
shapes in PetGear.swift, PetChristmas.swift and PetWardrobe.swift become Gear.cpp, the names and
colours in CatRenderer.swift Racks.hpp, and the cloth in its shader Cloth.hpp. script/windows.sh calls it, so whatever is new on the Mac is there
on Windows, too. Only what those files make use of is understood, and it stops at anything else.
    script/wardrobe.py          writes the three files, if anything has changed
    script/wardrobe.py check    only says whether they are up to date"""
import re, sys
from pathlib import Path
T = Path(__file__).resolve().parent.parent
MAC, WIN = T / 'Sources/ShadowMac', T / 'Windows/App'

def close(s, i):
    """The bracket that belongs to the one at i."""
    pair = {'(': ')', '{': '}', '[': ']'}; depth = []
    while i < len(s):
        c = s[i]
        if s.startswith('//', i): i = s.find('\n', i); continue
        if c in pair: depth.append(pair[c])
        elif depth and c == depth[-1]:
            depth.pop()
            if not depth: return i
        i += 1
    raise SystemExit('a bracket is never closed')
def split(s, by=','):
    parts, last, i = [], 0, 0
    while i < len(s):
        if s[i] in '([{': i = close(s, i)
        elif s[i] == by: parts.append(s[last:i]); last = i + 1
        i += 1
    return [p.strip() for p in parts + [s[last:]] if p.strip()]
def body(s, start):
    """What a function does, by the words it begins with."""
    a = s.index(start); b = s.index('{', a + len(start) - 1); return s[b + 1:close(s, b)]

PARAMS = {'bead': ['m', 'ink', 'p', 'r', 'steps'], 'pin': ['m', 'ink', 'p', 'r', 'heart'], 'loop': ['m', 'ink', 'radius', ('steps', '48'), ('flat', 'false'), 'line'],
          'loft': ['bone', 'steps', 'rings', ('ink', 'Ink::fabric'), 'point'], 'Mount': ['bone', 'at', 'scale', 'tilt', 'pitch'], 'rod': ['m', 'ink', 'from', 'to', 'r'],
          'headdress': ['type', 'height', 'scale']}
MEMBERS = {'wear': 'Wear', 'charm': 'Charm', 'pattern': 'Pattern', 'hat': 'Hat', 'clothes': 'Clothes', 'glasses': 'Eyewear', 'back': 'Back'} # of Finish
def call(name, args):
    given, named = [], {}
    for a in args:
        m = re.match(r'([a-z]\w*)\s*:\s*(?!:)(.*)', a, re.S)
        if m and not re.match(r'[^()]*\?', a.split(':')[0]): named[m[1]] = m[2]
        else: given.append(a)
    if name == 'Point' and 'repeating' in named: return f"Point({named['repeating']})"
    if not named: return f"{name}({', '.join(given)})"
    if name == 'loft' and named.pop('gold', None): named['ink'] = 'Ink::gold'
    if name == 'oval':
        order = ['tilt', 'yaw', 'box', 'steps']; assert set(named) <= set(order), named
        return f"oval({', '.join(given)}, {{{', '.join(f'.{k} = {named[k]}' for k in order if k in named)}}})"
    want = PARAMS.get(name)
    if not want: raise SystemExit(f'who is {name} with {named}?')
    out = list(given)
    for p in want[len(given):]:
        p, default = p if isinstance(p, tuple) else (p, None)
        if p in named: out.append(named.pop(p))
        elif default and named: out.append(default)
        elif named: raise SystemExit(f'{name} lacks {p}')
    if named: raise SystemExit(f'{name} has too much: {named}')
    if name == 'Mount' and re.fullmatch(r'[a-z]\w*', out[0]): out[0] = f'uint8_t({out[0]})'
    if name == 'loft' and re.search(r'(?<![\w.])\d', out[3]): out[3] = f'Ink({out[3]})'
    return f"Mount{{{', '.join(out)}}}" if name == 'Mount' else f"{name}({', '.join(out)})"

def calls(s):
    out, i = '', 0
    while i < len(s):
        m = re.compile(r'(?<![\w.:])([A-Za-z]\w*)\(').match(s, i) if (s[i].isalpha() and (i == 0 or not (s[i-1].isalnum() or s[i-1] in '_.:'))) else None
        if m:
            j = close(s, m.end() - 1); inner = [calls(a) for a in split(s[m.end():j])]
            out += call(m[1], inner); i = j + 1
        elif s[i] in '([': j = close(s, i); out += s[i] + calls(s[i + 1:j]) + s[j]; i = j + 1
        else: out += s[i]; i += 1
    return out
def spaced(s):
    s = re.sub(r'\s*,\s*', ', ', s)
    s = re.sub(r'(?<=[\w)\]])\s*(==|!=|<=|>=|&&|\|\||\+=|-=|\*=|/=|[*/<>=?+-])\s*(?=[\w(\-.&{!])', r' \1 ', s)
    s = re.sub(r'(?<=[\w)\]])\s*(?<!:):(?!:)\s*(?=[\w(\-.])', ' : ', s)
    return re.sub(r' {2,}', ' ', s).strip()
def expr(s, kind):
    s = ' '.join(s.split())
    s = re.sub(r'(\w+|\([^()]*\))\.isMultiple\(of:\s*(\d+)\)', r'(\1 % \2 == 0)', s)
    s = s.replace('.rawValue', '').replace('Self.', '').replace('Float.pi', 'round_').replace('2 * .pi', '2 * round_')
    s = re.sub(r'(?<![\w)\]])\.pi\b', 'round_', s)
    s = re.sub(r'\bInk\.(\w+)', r'Ink::\1', s); s = re.sub(r'(?:\bPoint|(?<![\w)\]]))\.zero\b', 'Point(0)', s)
    s = re.sub(r'\bFloat\(', 'float(', s); s = re.sub(r'\bInt\(', 'int(', s)
    s = re.sub(r'\bf\.(\w+)\s*(==|!=|=)\s*\.([a-z]\w*)', lambda m: f'f.{m[1]} {m[2]} {MEMBERS[m[1]]}::{m[3]}', s)
    s = re.sub(r'(==|!=)\s*\.([a-z]\w*)', rf'\1 {kind}::\2', s)
    s = re.sub(r'(?<![\w)\].])\.([a-z]\w*)', r'Ink::\1', s)
    s = re.sub(r'(?<=[a-z\]])\.(\d)\b', r'[\1]', s)
    s = re.sub(r'(?<![\w.])(\d+\.\d+)(?![\w.])', r'\1f', s)
    s = re.sub(r'\[(Ink::[^\[\]]+)\]\[', r'std::array{\1}[', s) # one of several inks
    return spaced(calls(s))

def plain(rows, pad):
    """One statement needs no brackets around it."""
    return len(rows) == 1 and not rows[0].strip().startswith('//')
def lines(s):
    """Statements, with their blocks still in them."""
    out, i, start, n = [], 0, 0, len(s)
    def put(a, b):
        t = s[a:b].strip()
        if t: out.append(t)
    while i < n:
        c = s[i]
        if s.startswith('//', i):
            put(start, i); j = s.find('\n', i); j = n if j < 0 else j; out.append(s[i:j].strip()); i = start = j + 1; continue
        if c in '([{': i = close(s, i) + 1; continue
        if c == ';': put(start, i); start = i + 1
        elif c == '\n':
            t, rest = s[start:i].rstrip(), s[i:].lstrip()
            if t.strip() and not re.search(r'([,+*/=?:(&|]|(?<!\w)-)$', t) and not re.match(r'([+*/?&|]|-\s|\.\w|\{|else\b|:)', rest): put(start, i); start = i + 1
        i += 1
    put(start, n); return out
def cond(s, kind): 
    parts = split(s); return ' && '.join(f'({expr(p, kind)})' if len(parts) > 1 and '||' in p else expr(p, kind) for p in parts)
def wrap(pad, t):
    if len(pad) + len(t) <= 158: return [pad + t]
    best = None; depth = 0
    for i, c in enumerate(t):
        if c in '([{': depth += 1
        elif c in ')]}': depth -= 1
        elif c == ',' and len(pad) + i < 156 and depth <= 2: best = i
    return [pad + t[:best + 1]] + wrap(pad + '    ', t[best + 1:].strip()) if best else [pad + t]
def closure(c, params, kind, pad):
    head, rest = re.match(r'\s*([\w, ]+?)\s+in\b(.*)', c, re.S).groups()
    names = [p.strip() for p in head.split(',')]; st = lines(rest)
    real = [x for x in st if not x.startswith('//')]
    if len(real) == 1 and not real[0].startswith('return'): st = ['return ' + x if x == real[0] else x for x in st]
    inner = block(st, kind, pad + '    ')
    return f"[&]({', '.join('float ' + n for n in names)}) -> Point {{", inner
def statement(t, kind, pad):
    if t.startswith('//'): return [pad + t]
    if m := re.match(r'switch (\w+) \{', t): return switch(m[1], t[m.end():close(t, m.end() - 1)], kind, pad)
    if m := re.match(r'for (\w+)(?:: Float)? in (.+?) \{', t, re.S):
        v, r = m[1], m[2]; inner = block(lines(t[m.end():close(t, m.end() - 1)]), kind, pad + '    ')
        if q := re.match(r'(.+?)(\.\.<|\.\.\.)(.+)', r): head = f"for (int {v} = {expr(q[1], kind)}; {v} {'<' if q[2] == '..<' else '<='} {expr(q[3], kind)}; {v}++) {{"
        elif r.startswith('[') and all(re.fullmatch(r'[a-z]\w*', x) for x in split(r[1:-1])): head = f'for (const auto &{v} : {{{", ".join(split(r[1:-1]))}}}) {{'
        elif r.startswith('['): head = f"for (const float {v} : {{{', '.join(x if 'f' in x else x + '.f' if '.' not in x else x for x in (expr(p, kind) for p in split(r[1:-1])))}}}) {{"
        else: head = f'for (const float {v} : {r}) {{'
        return [pad + head[:-2]] + inner if plain(inner, pad) else [pad + head] + inner + [pad + '}']
    if t.startswith('if '):
        out, parts = [], []; first = True
        while t:
            m = re.match(r'(?:else )?if (.+?) \{', t, re.S) or re.match(r'else \{', t)
            j = close(t, m.end() - 1); inner = block(lines(t[m.end():j]), kind, pad + '    ')
            word = f'if ({cond(m[1], kind)}) {{' if m.lastindex else '{'
            out = out + [pad + word] if first else out[:-1] + [pad + '} else ' + word]
            out += inner + [pad + '}']; parts.append((word, inner)); first = False; t = t[j + 1:].strip()
        if all(plain(i, pad) for _, i in parts):
            return [l for n, (w, i) in enumerate(parts) for l in [pad + ('else ' if n else '') + w[:-2] if w != '{' else pad + 'else'] + i]
        return out
    if m := re.match(r'guard (.+?) else \{(.*)\}$', t, re.S):
        return [pad + f'if (!({cond(m[1], kind)}))', pad + '    ' + (m[2].strip() + ';')]
    if m := re.match(r'func (\w+)\(([^)]*)\) -> (\w+) \{', t):
        takes = ', '.join('float ' + re.match(r'_ (\w+): Float$', p)[1] for p in split(m[2]))
        st = lines(t[m.end():close(t, m.end() - 1)])
        if len(st) == 1 and not st[0].startswith('return'): st = ['return ' + st[0]]
        return [pad + f"const auto {m[1]} = [&]({takes}) -> {m[3].replace('Float', 'float')} {{"] + block(st, kind, pad + '    ') + [pad + '};']
    if m := re.match(r'(let|var) ', t):
        out = []
        for d in split(t[4:]):
            q = re.match(r'(\w+)(?::\s*([\w\[\]]+))?\s*(?:=\s*(.*))?$', d, re.S)
            kindof = {'Float': 'float', 'UInt8': 'uint8_t'}.get(q[2], 'auto')
            if q[2] == '[Float]': out.append(pad + f"const std::array<float, 2> {q[1]}{{{expr(q[3][1:-1], kind)}}};"); continue
            if not q[3]: out.append(pad + f'{kindof} {q[1]};'); continue
            const = 'const ' if m[1] == 'let' else ''; ref = '&' if re.match(r'mesh\.\w+\[', q[3]) else ''
            out += wrap(pad, f'{const}{kindof} {ref}{q[1]} = {expr(q[3], kind)};')
        return out
    if t in ('break', 'continue', 'return'): return [pad + t + ';']
    if t.startswith('return '): return wrap(pad, 'return ' + expr(t[7:], kind) + ';')
    if m := re.match(r'(loft|loop)\(', t):
        j = close(t, m.end() - 1); rest = t[j + 1:].strip()
        if rest.startswith('{'):
            args = t[m.end():j]; head, inner = closure(rest[1:close(rest, 0)], 0, kind, pad)
            key = 'line' if m[1] == 'loop' else 'point'
            opening = expr(f'{m[1]}({args}, {key}: HERE)', kind)[:-len('HERE)')]
            if len(inner) == 1 and len(pad) + len(opening) + len(head) + len(inner[0].strip()) < 150: return [pad + opening + head + ' ' + inner[0].strip() + ' });']
            return [pad + opening + head] + inner + [pad + '});']
    return wrap(pad, expr(t, kind) + ';')
def block(st, kind, pad): return [l for t in st for l in statement(t, kind, pad)]
def switch(what, s, kind, pad):
    out = [pad + f'switch ({what}) {{']; found = list(re.finditer(r'(?m)^\s*(case ([^\n:]*(?:\n\s+\.[^\n:]*)*):|default:)', s))
    for n, m in enumerate(found):
        end = found[n + 1].start() if n + 1 < len(found) else len(s); inner = s[m.end():end]
        labels = [f"case {kind}::{x.strip()[1:]}:" for x in m[2].split(',')] if m[2] else ['default:']
        st = lines(inner); rows = block([x for x in st if x != 'break'], kind, pad + '    ')
        row = ' '.join(labels); scope = any(x.startswith(('let ', 'var ', 'func ')) for x in st)
        out.append(pad + row + (' {' if scope else ''))
        out += rows + [pad + '    break;'] + ([pad + '}'] if scope else [])
    return out + [pad + '}']

BYHAND = {'raised', 'oval', 'bead', 'rod', 'loop', 'pin', 'loft', 'point'} # these are in Finish.cpp
TYPES = {'PetFinish.Hat': 'Hat', 'PetFinish.Clothes': 'Clothes', 'PetFinish.Eyewear': 'Eyewear', 'PetFinish.Back': 'Back', 'Mount': 'const Mount &', 'SCMesh': 'const SCMesh &',
         'Point': 'Point', 'Float': 'float', 'Int': 'int', 'Bool': 'bool', 'Ink': 'Ink', 'UInt8': 'uint8_t'}
def shapes():
    """Every function there is to shape something, in one struct, so that they can stand in any order."""
    found = []
    for file in ['PetWardrobe', 'PetGear', 'PetChristmas']:
        if not (f := MAC / f'{file}.swift').exists(): continue
        s = f.read_text()
        for e in re.finditer(r'(?m)^(?:private )?extension PetTrim \{', s):
            part = s[e.end():close(s, e.end() - 1)]
            for m in re.finditer(r'(?m)^ {4}(?:private |static |mutating )*func (\w+)\(', part):
                if m[1] in BYHAND: continue
                j = close(part, m.end() - 1); b = part.index('{', j); takes = split(part[m.end():j]); gives = part[j + 1:b].replace('->', '').strip()
                words = []; at = m.start()
                while (q := part.rfind('\n', 0, at - 1) + 1) < at and part[q:at].strip().startswith('//'): words.insert(0, part[q:at].strip().lstrip('/ ')); at = q
                found.append((m[1], takes, gives, part[b + 1:close(part, b)], words))
    for name, takes, _, _, _ in found:
        PARAMS[name] = [re.match(r'(\w+)', t)[1] for t in takes]
    out = []
    for name, takes, gives, inside, words in found:
        args, kind = [], 'Hat'
        if name == 'make': # all of it, from what he has been given
            for x, y in [(r'return (nil|meshwork(\.indices\.isEmpty \? nil : meshwork)?)\b(?!\.)', 'return'), (r'\n\s*(var meshwork = PetTrim\(\)|let style = outfit\.wardrobe|let mesh = sc_model_mesh\(pet\.handle\))', ''),
                         (r'\bmeshwork\.', ''), (r'\b(outfit|style)\.', 'f.'), (r'var joint: UInt8\?', 'var joint = -1'), (r'guard let joint else', 'guard joint >= 0 else'),
                         (r'pet\.name == ("\w+")', r'who == L\1'), (r'pet\.isDog\b', 'canine'), (r'\n\s*return\s*$', '\n')]: inside = re.sub(x, y, inside)
            args, takes = ['const Finish &f', 'const SCMesh &mesh', 'const wstring &who', 'bool canine'], []
        for t in takes:
            label, inner, type_ = re.match(r'(\w+)(?:\s+(\w+))?\s*:\s*([\w.]+)', t).groups(); inner = inner or label
            c = TYPES[type_]; args.append(c + ('' if c.endswith('&') else ' ') + ('small_' if inner == 'small' else inner)) # Windows has a type of that name
            if type_.startswith('PetFinish.'): kind = c
        st = lines(inside)
        if gives and len(st) == 1 and not st[0].startswith('return'): st = ['return ' + st[0]]
        rows = [re.sub(r'\bsmall\b', 'small_', l) for l in block(st, kind, '        ')]
        if name == 'make': gives = ''
        out += ['    /// ' + w for w in words] + [f"    {gives or 'void'} {name}({', '.join(args)}) {{"] + rows + ['    }']
    return '\n'.join(out)
def racks():
    s = (MAC / 'CatRenderer.swift').read_text(); out, tables = [], []
    for name, table in [('Hat', 'hats'), ('Clothes', 'clothes'), ('Eyewear', 'glasses'), ('Back', 'backs')]:
        b = body(s, f'enum {name}: String, Codable, CaseIterable {{'); cases = re.findall(r'(\w+) = "([^"]+)"', b); colour = {}
        for names, c in re.findall(r'case ([^\n]*?): return (0x[0-9a-fA-F]{6}|0)', b):
            for n in names.split(','): colour[n.strip()[1:]] = c
        missing = [c for c, _ in cases if c not in colour]
        if missing: raise SystemExit(f'no colour for {missing}')
        def rows(items, pad='    ', wide=150):
            r, line = [], pad
            for it in items:
                if len(line) + len(it) > wide: r.append(line.rstrip()); line = pad
                line += it + ', '
            return '\n'.join(r + [line.rstrip(', ')])
        out.append(f"enum class {name} : uint32_t {{\n{rows([c for c, _ in cases])}\n}};")
        tables.append(f"constexpr Piece {table}[] = {{\n" + rows([f'{{L"{n}", {colour[c]}}}' for c, n in cases]) + '\n};')
    # These have no names of their own there.
    studio = (MAC / 'PetStudio.swift').read_text(); labels = re.findall(r'"([^"]+)"', re.search(r'selection: \$draft\.finish\.pattern,\s*label: \{ \[([^\]]+)\]', studio)[1])
    for name, table in [('Wear', 'wears'), ('Pattern', 'patterns'), ('Charm', 'charms')]:
        cases = [c.strip() for c in re.search(rf'enum {name}: UInt32, Codable, CaseIterable \{{ case ([^}}]+)\}}', s)[1].split(',')]
        said = labels if name == 'Pattern' else ['Midnight' if name == 'Charm' and c == 'clock' else c.capitalize() for c in cases]; assert len(said) == len(cases), name
        out.append(f"enum class {name} : uint32_t {{ {', '.join(cases)} }};")
        tables.append(f"constexpr const wchar_t *{table}[] = {{" + ', '.join(f'L"{x}"' for x in said) + '};')
    c = (MAC / 'PetChristmas.swift').read_text(); cases = re.findall(r'(\w+) = "([^"]+)"', body(c, 'enum ChristmasLook: String, CaseIterable {'))
    out.append(f"enum class ChristmasLook {{ {', '.join(x for x, _ in cases)} }};")
    tables.append('constexpr const wchar_t *christmas[] = {' + ', '.join(f'L"{y}"' for _, y in cases) + '};')
    return '\n'.join(out + ['namespace racks {', 'struct Piece {', '    const wchar_t *name;', '    uint32_t dye; // before anybody has chosen another colour', '};'] + tables + ['} // namespace racks'])
def cloth():
    s = (MAC / 'CatRenderer.swift').read_text(); out = []
    for name in ['float3 rgb24(', 'float stroke(', 'float3 fabric(', 'float3 marking(', 'float3 clothes(']:
        a = s.index(name); a = s.rfind('\n', 0, a) + 1; b = s.index('{', a); e = close(s, b) + 1
        # The words above it belong to it
        while (p := s.rfind('\n', 0, a - 1) + 1) and s[p:a].strip().startswith('//'): a = p
        t = s[a:e]; pad = len(re.match(r' *', t)[0]); t = '\n'.join(l[pad:] for l in t.split('\n'))
        for x, y in [(r'\bmix\(', 'lerp('), (r'\bfract\(', 'frac('), (r'\bconstant\b', ''), (r'float3\(([\d.]+)\)', r'float3(\1, \1, \1)'), (r'float2\(([\d.]+)\)', r'float2(\1, \1)'),
                     (r'(?<![\w.])\.(\d)', r'0.\1'), (r'(\d)\.(?![\d\w])', r'\1')]: t = re.sub(x, y, t)
        t = re.sub(r'\bdfdx\(', 'ddx(', t); t = re.sub(r'\bdfdy\(', 'ddy(', t); t = re.sub(r'\bpoint\b', 'at', t)
        out.append('\n'.join(l if l.strip().startswith('//') else re.match(r' *', l)[0] + spaced_shader(l.strip()) for l in t.split('\n')))
    # What the pieces are dyed with, and how much they shine.
    a = s.index('switch(id) {'); b = close(s, a + 11) + 1; g = re.search(r'float gloss=([^;]+);', s[b:b + 400])
    t = '\n'.join(l.strip() for l in s[a:b].split('\n'))
    for x, y in [(r'\bmix\(', 'lerp('), (r'paint\.', ''), (r'(?<![\w.])\.(\d)', r'0.\1'), (r'(\d)\.(?![\d\w])', r'\1'), (r'float3\(1\)', 'float3(1, 1, 1)')]:
        t = re.sub(x, y, t)
    rows = [spaced_shader(l) for l in t.split('\n')]
    rows = ['    ' + ('    ' if l.startswith(('case', 'default')) else '') + l for l in rows]
    shine = spaced_shader(re.sub(r'(?<![\w.])\.(\d)', r'0.\1', g[1]))
    out.append('// What a piece is dyed with. The numbers are those of Trim::Ink.\nfloat3 pigmentOf(uint id, float3 n) {\n    const float3 hat = rgb24(room.x);\n    float3 pigment;\n'
               + '\n'.join(rows) + '\n    return pigment;\n}\nfloat glossOf(uint id) { return ' + re.sub(r' ?: ?', ' : ', shine) + '; }')
    return '\n'.join(out)
def sets():
    s = (MAC / 'PetChristmas.swift').read_text(); b = body(s, 'var clothes: PetFinish {')
    b = re.sub(r'\n\s*(var item = PetFinish\(\)|return item)', '', b).replace('item.wardrobe.', 'f.').replace('item.', 'f.').replace('switch self', 'switch look')
    return '\n'.join(block(lines(b), 'ChristmasLook', '    '))
def inks():
    s = (MAC / 'PetGear.swift').read_text(); b = body(s, 'enum Ink: Float {')
    return ', '.join(re.sub(r'\s*=\s*', ' = ', x) for row in re.findall(r'case ([^\n]+)', b) for x in split(row))
def spaced_shader(s):
    code, _, words = s.partition('//')
    code = re.sub(r'(\d)e-(\d)', r'\1e~\2', code); code = re.sub(r'\s*,\s*', ', ', code); code = re.sub(r'(?<=[\w)\]])\s*(==|!=|<=|>=|&&|\|\||\+=|-=|\*=|/=|>>|<<|[*/<>=?+&-])\s*(?=[\w(\-.!])', r' \1 ', code)
    code = re.sub(r'\b(if|for|switch)\(', r'\1 (', code); code = re.sub(r'\) *\{', ') {', code)
    return re.sub(r' {2,}', ' ', code).strip().replace('e~', 'e-') + (('  //' if code.strip() else '//') + words if words else '')
SAYS = '// Made by script/wardrobe.py from what the Mac app has, for both to have the same. Change it there.\n'
FILES = {
    'Racks.hpp': lambda: '#pragma once\n// Everything there is to put on, in the order of the Mac app, with its names and its colours.\n' + SAYS + '#include "Base.hpp"\n\nnamespace win {\n' + racks()
    + '\n/// What a piece of all that is dyed with. The shader knows them by their numbers.\nenum class Ink {\n    ' + inks() + '\n};\n} // namespace win\n',
    'Gear.cpp': lambda: '// The shapes of hats, glasses and what is carried on the back.\n' + SAYS + '''#include "Finish.hpp"

namespace win {
namespace {
// All of it is worked out in single precision, as on the Mac.
constexpr float round_ = float(pi);
[[maybe_unused]] float sin(float v) { return std::sin(v); }
[[maybe_unused]] float cos(float v) { return std::cos(v); }
[[maybe_unused]] float exp(float v) { return std::exp(v); }
[[maybe_unused]] float abs(float v) { return std::abs(v); }
[[maybe_unused]] float sqrt(float v) { return std::sqrt(v); }
[[maybe_unused]] float pow(float v, float e) { return std::pow(v, e); }
[[maybe_unused]] float atan2(float y, float x) { return std::atan2(y, x); }
[[maybe_unused]] float max(float a, float b) { return std::max(a, b); }
[[maybe_unused]] float min(float a, float b) { return std::min(a, b); }
Trim::Point simd_min(Trim::Point a, Trim::Point b) { return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}; }
Trim::Point simd_max(Trim::Point a, Trim::Point b) { return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}; }

struct Gear : Trim {
    void celebration(const SCMesh &mesh, bool dog, bool crown, bool band, bool year, bool cape, bool rocket, bool clock, bool bow) {
        if (!(crown || band || year || cape || rocket || clock || bow))
            return;
        SCMemeMesh extra{};
        if (auto *owner = sc_gala_make(&mesh, dog, {crown, band, year, cape, rocket, clock, bow}, &extra)) {
            const auto base = uint32_t(vertices.size());
            vertices.insert(vertices.end(), extra.vertices, extra.vertices + extra.vertexCount);
            for (int i = 0; i < extra.indexCount; ++i)
                indices.push_back(base + extra.indices[i]);
            sc_gala_free(owner);
        }
    }
''' + shapes() + '''
};
} // namespace
Trim Trim::make(const Finish &f, const SCMesh &mesh, const wstring &who, bool canine) {
    Gear g;
    g.make(f, mesh, who, canine);
    return g;
}
/// A whole set at once. All of it can be changed or taken off again afterwards.
Finish Finish::christmas(ChristmasLook look) {
    Finish f;
''' + sets() + '''
    return f;
}
} // namespace win
''',
    'Cloth.hpp': lambda: '#pragma once\n// What clothes, scarves, markings and all the rest look like: a part of the shader in Studio.cpp.\n' + SAYS + 'namespace win {\nconstexpr char cloth[] = R"(\n' + cloth() + '\n)";\n} // namespace win\n',
}
if __name__ == '__main__':
    old = []
    for name, make in FILES.items():
        text = make(); f = WIN / name
        if not f.exists() or f.read_text() != text:
            old.append(name)
            if 'check' not in sys.argv: f.write_text(text)
    print(('out of date: ' if 'check' in sys.argv else 'made: ') + ', '.join(old) if old else 'what there is to wear is the same on both')
    sys.exit('check' in sys.argv and bool(old))
