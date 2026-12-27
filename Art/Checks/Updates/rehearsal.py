#!/usr/bin/env python3
"""Install a disposable app from a loopback-only server on a test Mac."""
import http.server
import os
from pathlib import Path
import plistlib
import secrets
import shutil
import subprocess
import sys
import tempfile
import threading
import time

root = Path(__file__).resolve().parents[3]
here = Path(__file__).resolve().parent
tools = root/"Art/Pipeline/Updates"
sys.path.insert(0, str(tools))
sys.dont_write_bytecode = True
from feed import document


def run(*cmd, quiet=False):
    return subprocess.run(cmd, check=True, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE if quiet else None, text=True).stdout.strip()


def exercise(directory):
    sdk = directory/"sdk"
    sdk.mkdir()
    run(tools/"fetch.sh",sdk)
    key = directory/"private"
    pub = run("xcrun","swift",here/"Key.swift",key)
    assert len(pub)==44 and pub!=(tools/"Shadow.pub").read_text().strip()
    probe = directory/"Probe"
    run("xcrun","clang","-Wall","-Wextra","-Werror","-fobjc-arc","-mmacosx-version-min=14.0",
        "-F"+str(sdk),"-framework","Cocoa","-framework","Sparkle","-Wl,-rpath,@executable_path/../Frameworks",
        "-o",probe,here/"Probe.m")
    sign = [sdk/"bin/sign_update","--ed-key-file",key]
    files = {}
    class Local(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            data = files.get(self.path)
            if data is None:
                self.send_error(404)
                return
            self.send_response(200)
            self.send_header("Content-Type","text/xml" if self.path.endswith(".xml") else "application/zip")
            self.send_header("Content-Length",str(len(data)))
            self.end_headers()
            self.wfile.write(data)
        def log_message(self,*args): pass

    with http.server.ThreadingHTTPServer(("127.0.0.1",0),Local) as server:
        thread = threading.Thread(target=server.serve_forever,daemon=True)
        thread.start()
        address = "http://127.0.0.1:"+str(server.server_port)
        for case in ("current","bad-feed","wrong-id","bad-archive","install"):
            name = "Probe"+secrets.token_hex(5)
            identifier = "local.shadowcat.updatefixture."+name
            folder = directory/case
            original = folder/(name+".app")
            contents = original/"Contents"
            (contents/"MacOS").mkdir(parents=True)
            (folder/"result.log").touch()
            shutil.copy2(probe,contents/"MacOS"/name)
            meta = dict(CFBundleIdentifier=identifier,CFBundlePackageType="APPL",CFBundleName=name,
                        CFBundleExecutable=name,CFBundleShortVersionString="1.0",CFBundleVersion="1",
                        LSMinimumSystemVersion="14.0",LSUIElement=True,
                        NSAppTransportSecurity={"NSAllowsLocalNetworking":True})
            plist = contents/"Info.plist"
            plist.write_bytes(plistlib.dumps(meta))
            run(tools/"configure.sh",plist,pub)
            meta = plistlib.loads(plist.read_bytes())
            meta["SUFeedURL"] = address+"/"+case+".xml"
            plist.write_bytes(plistlib.dumps(meta))
            run("env","SHADOW_SIGN=-",tools/"embed.sh",sdk,original,quiet=True)
            upgrade = folder/"Next"/original.name
            run("ditto",original,upgrade)
            meta.update(CFBundleShortVersionString="2.0",CFBundleVersion="2")
            (upgrade/"Contents/Info.plist").write_bytes(plistlib.dumps(meta))
            run("codesign","--force","--sign","-","--timestamp=none",upgrade,quiet=True)
            archive = folder/"update.zip"
            run("ditto","-c","-k","--keepParent",upgrade,archive)
            signature = run(*sign,"-p",archive)
            assert len(signature)==88
            run(*sign,"--verify",archive,signature)
            feed = folder/(case+".xml")
            feed.write_bytes(document(identifier if case!="wrong-id" else identifier+".other",
                        "2.0","1" if case=="current" else "2",address+"/update.zip",archive,signature,
                        "Isolated test release"))
            run(*sign,feed)
            run(*sign,"--verify",feed)
            xml = feed.read_bytes()
            if case=="bad-feed":
                changed = xml.replace(b"Isolated test release",b"Changed  test release")
                assert changed != xml
                xml=changed
            payload=archive.read_bytes()
            if case=="bad-archive":
                payload=payload[:50]+bytes([payload[50]^1])+payload[51:]
            files.clear()
            files["/"+case+".xml"]=xml
            files["/update.zip"]=payload
            result = folder/"result.log"
            run("open","-g","-j","-n",original)
            deadline=time.monotonic()+100
            while time.monotonic()<deadline:
                text=result.read_text()
                if any(v in text for v in ("REJECTED","CURRENT","LAUNCHED 2","TIMEOUT","CONFIGURATION","UNEXPECTED")):
                    break
                time.sleep(.2)
            print(case," / ".join(text.strip().splitlines()),flush=True)
            version = plistlib.loads(plist.read_bytes())["CFBundleVersion"]
            assert "LAUNCHED 1" in text and "CHECK" in text
            if case=="install":
                assert all(v in text for v in ("OFFER","DOWNLOAD","READY","LAUNCHED 2")) and version=="2"
                run("codesign","--verify","--deep","--strict",original)
            else:
                assert "READY" not in text and "LAUNCHED 2" not in text and version=="1"
                assert ("CURRENT" if case=="current" else "REJECTED") in text
                if case=="bad-archive": assert "DOWNLOAD" in text
                else: assert "DOWNLOAD" not in text
            subprocess.run(["defaults","delete",identifier],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,check=False)
        server.shutdown()


if __name__=="__main__":
    os.umask(0o077)
    with tempfile.TemporaryDirectory(prefix="ShadowUpdateTest.") as space:
        exercise(Path(space))
