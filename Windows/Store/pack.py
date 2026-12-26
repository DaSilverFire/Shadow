"""Puts the finished Windows app into a package for the Microsoft Store, which signs it:

    pack.py <Shadow.exe> <who.json> <Shadow.msix>

who.json has the four values that the Partner Center shows under Product identity once a name has
been reserved: "name" (Package/Identity/Name), "publisher" (CN=...), "who" (PublisherDisplayName)
and "title", the reserved name. The package itself isn't signed. Microsoft does that.

An .msix is a zip file with a list of what is in it, and a fingerprint for every 64 KB. Needs Pillow.
"""
import base64, hashlib, io, json, re, struct, sys, zlib
from pathlib import Path
from xml.sax.saxutils import escape
from PIL import Image

here = Path(__file__).resolve().parent
root = here.parent.parent


def images():
    """His head from the app's own icon, in the sizes that Windows asks for."""
    big = max((Image.open(io.BytesIO(d)) for d in icons(root / 'Assets/Shadow.ico')), key=lambda i: i.size[0]).convert('RGBA')
    def at(side, room=1.):
        page = Image.new('RGBA', (side, side))
        inner = round(side * room)
        page.alpha_composite(big.resize((inner, inner), Image.LANCZOS), ((side - inner) // 2,) * 2)
        out = io.BytesIO()
        page.save(out, 'PNG', optimize=True)
        return out.getvalue()
    yield 'Images/StoreLogo.png', at(50)
    yield 'Images/Square150x150Logo.png', at(150, .66)
    yield 'Images/Square44x44Logo.png', at(88)  # for fine displays, and for others Windows makes it smaller


def icons(path):
    data = path.read_bytes()
    for i in range(struct.unpack_from('<H', data, 4)[0]):
        size, at = struct.unpack_from('<II', data, 6 + 16 * i + 8)
        one = data[at:at + size]
        # Small ones may be plain bitmaps, which only make sense inside of an .ico
        yield one if one[:4] == b'\x89PNG' else b'\0\0\1\0\1\0' + data[6 + 16 * i:6 + 16 * i + 12] + struct.pack('<I', 22) + one


def main(exe, who, out):
    who = json.loads(Path(who).read_text())
    program = Path(exe).read_bytes()
    assert program[:2] == b'MZ', 'that is no Windows program'
    numbers = re.search(r'FILEVERSION (\d+),(\d+),(\d+)', (root / 'Windows/Shadow.rc').read_text()).groups()
    # The Store keeps the last number for itself, so it has to be 0. Every new package needs a higher one before that.
    version = f'{numbers[0]}.{numbers[1]}.{who.get("build", numbers[2])}.0'
    manifest = (here / 'AppxManifest.xml').read_text()
    for key in ('name', 'publisher', 'who', 'title'):
        assert who.get(key), f'{key} is missing in who.json'
        manifest = manifest.replace(f'@{key}@', escape(who[key], {'"': '&quot;'}))
    manifest = manifest.replace('@version@', version)
    assert '@' not in re.sub(r'[\w.]+@[\w.]+', '', manifest), 'something is still open in the manifest'
    files = [('Shadow.exe', program), *images(), ('AppxManifest.xml', manifest.encode())]
    for licence in sorted((root / 'Windows/Licenses').iterdir()):
        files.insert(-1, ('Licenses/' + licence.name, licence.read_bytes()))

    blocks = ['<?xml version="1.0" encoding="UTF-8" standalone="no"?>\r\n<BlockMap xmlns="http://schemas.microsoft.com/appx/2010/blockmap" '
              'HashMethod="http://www.w3.org/2001/04/xmlenc#sha256">']
    body, listed, kinds = io.BytesIO(), [], {}

    def add(name, data, mapped=True):
        path = name.replace(' ', '%20').encode()
        kinds.setdefault(name.rsplit('.', 1)[-1].lower() if '.' in name else '', None)
        # Every 64 KB is packed so that it can be unpacked by itself
        press = zlib.compressobj(9, zlib.DEFLATED, -15)
        pieces = [press.compress(data[i:i + 65536]) + press.flush(zlib.Z_FULL_FLUSH) for i in range(0, len(data), 65536)]
        packed = b''.join(pieces) + press.flush(zlib.Z_FINISH)
        head = struct.pack('<4sHHHHHIIIHH', b'PK\3\4', 20, 0, 8, 0, 0x21, zlib.crc32(data), len(packed), len(data), len(path), 0) + path
        listed.append((path, zlib.crc32(data), len(packed), len(data), body.tell()))
        body.write(head + packed)
        if mapped:
            blocks.append(f'<File Name="{escape(name.replace("/", chr(92)))}" Size="{len(data)}" LfhSize="{len(head)}">' + ''.join(
                f'<Block Hash="{base64.b64encode(hashlib.sha256(data[n * 65536:(n + 1) * 65536]).digest()).decode()}" Size="{len(p)}"/>' for n, p in enumerate(pieces)) + '</File>')
    for name, data in files:
        add(name, data)
    blocks.append('</BlockMap>')
    add('AppxBlockMap.xml', ''.join(blocks).encode(), False)
    known = {'exe': 'application/x-msdownload', 'png': 'image/png', 'txt': 'text/plain', 'md': 'text/markdown', 'xml': 'application/vnd.ms-appx.manifest+xml'}
    types = ''.join(f'<Default Extension="{k}" ContentType="{known.get(k, "application/octet-stream")}"/>' for k in sorted(kinds) if k)
    plain = ''.join(f'<Override PartName="/{n.replace(" ", "%20")}" ContentType="application/octet-stream"/>' for n, _ in files if '.' not in n.rsplit('/', 1)[-1])
    add('[Content_Types].xml', ('<?xml version="1.0" encoding="UTF-8" standalone="yes"?>\r\n<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
        + types + '<Override PartName="/AppxBlockMap.xml" ContentType="application/vnd.ms-appx.blockmap+xml"/>' + plain + '</Types>').encode(), False)
    start = body.tell()
    for path, crc, packed, size, at in listed:
        body.write(struct.pack('<4sHHHHHHIIIHHHHHII', b'PK\1\2', 20, 20, 0, 8, 0, 0x21, crc, packed, size, len(path), 0, 0, 0, 0, 0, at) + path)
    body.write(struct.pack('<4sHHHHIIH', b'PK\5\6', 0, 0, len(listed), len(listed), body.tell() - start, start, 0))
    Path(out).write_bytes(body.getvalue())
    print(f'{out}: {len(body.getvalue()):,} bytes, {len(files)} files, version {version}')


if __name__ == '__main__':
    main(*sys.argv[1:4])
