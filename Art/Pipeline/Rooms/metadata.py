"""Drop Blender render comments without decoding or re-encoding any pixels."""
from pathlib import Path
import sys
from stage import expected


def without_comments(raw):
    if raw.startswith(b"\x89PNG\r\n\x1a\n"):
        pos=8
        out=bytearray(raw[:pos])
        while pos<len(raw):
            end=pos+12+int.from_bytes(raw[pos:pos+4],'big')
            if end>len(raw):
                raise ValueError("Truncated PNG chunk")
            if raw[pos+4:pos+8] not in (b"tEXt",b"iTXt",b"zTXt"):
                out.extend(raw[pos:end])
            pos=end
        return bytes(out)
    if raw.startswith(b"\xff\xd8"):
        pos=2
        out=bytearray(raw[:pos])
        while raw[pos:pos+2] != b"\xff\xda":
            if raw[pos]!=255:
                raise ValueError("Unexpected JPEG header")
            end=pos+2+int.from_bytes(raw[pos+2:pos+4],'big')
            if end>len(raw) or end<=pos+2:
                raise ValueError("Truncated JPEG metadata")
            if raw[pos+1]!=254:
                out.extend(raw[pos:end])
            pos=end
        out.extend(raw[pos:])
        return bytes(out)
    raise ValueError("Unknown render format")


if __name__=="__main__":
    src, dest=map(Path,sys.argv[1:])
    dest.mkdir(exist_ok=False,parents=True)
    for name in expected():
        raw=(src/name).read_bytes()
        cooked=without_comments(raw)
        assert without_comments(cooked)==cooked
        (dest/name).write_bytes(cooked)
        print('Removed',len(raw)-len(cooked),'metadata bytes from',name)
