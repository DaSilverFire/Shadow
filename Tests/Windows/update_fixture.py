"""Create offline signed test packages using a temporary Ed25519 key, never the owner's key."""
from pathlib import Path
import base64
import copy
import json
import shutil
import subprocess
import sys
import tempfile
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "Windows/Updates"))
import feed

def main(probe, destination):
    destination.mkdir(parents=True, exist_ok=False)
    with tempfile.TemporaryDirectory(prefix="shadow-test-") as d:
        scratch = Path(d)
        key = scratch / "ephemeral.pem"
        subprocess.run(["openssl", "genpkey", "-algorithm", "Ed25519", "-out", key], check=True)
        public = subprocess.check_output(["openssl", "pkey", "-in", key, "-pubout", "-outform", "DER"])[-32:]
        (destination / "test.pub").write_bytes(public)

        def issue(data, filename):
            body = feed.canonical(data)
            msg = scratch / "message.bin"
            msg.write_bytes(feed.DOMAIN + body)
            sig = subprocess.check_output(["openssl", "pkeyutl", "-sign", "-rawin", "-inkey", key, "-in", msg])
            record = dict(payload=body.decode(), signature=base64.b64encode(sig).decode())
            (destination / filename).write_bytes(feed.canonical(record))

        version_header = Path(__file__).resolve().parents[2] / "Windows/Version.h"
        build = int(next(s.split()[-1] for s in version_header.read_text().split("#else", 1)[-1].splitlines() if s.startswith("#define SHADOW_BUILD ")))
        if probe.is_dir():
            # A supplied production folder is verified but never run. Keep this
            # test signature and its test.pub in the disposable output folder.
            archive = destination / "Shadow-0.7.1-Windows-x64.zip"
            feed.package(probe, archive, "0.7.1", build)
            data = json.loads(feed.manifest(probe, archive, "0.7.1", build, "v0.7.1", "Compatibility test"))
            issue(data, feed.FEED)
            return
        portable = scratch / "new"
        for name in feed.FILES:
            f = portable / name
            f.parent.mkdir(exist_ok=True, parents=True)
            if name == "Shadow.exe":
                shutil.copyfile(probe, f)
            else:
                f.write_bytes(("test release " + name).encode())
        archive = destination / "Shadow-0.7.2-Windows-x64.zip"
        feed.package(portable, archive, "0.7.2", 65000)
        data = json.loads(feed.manifest(portable, archive, "0.7.2", 65000, "v4.0", "Test update"))
        issue(data, feed.FEED)
        for name, field, value in (
            ("product", "product", "local.other.app"), ("arch", "platform", "macOS"),
            ("old", "build", 34), ("lower", "version", "3.7"), ("url", "tag", "v4.0/other"),
            ("huge", "size", 999999999), ("badname", "file", "Other.zip")):
            issue(dict(data, **{field: value}), name + ".json")
        for name, field, value in (
            ("duplicate", "name", feed.FILES[1]), ("traversal", "name", "../outside.txt"),
            ("overlap", "size", data["size"]), ("outside", "offset", data["size"]),
            ("wronghash", "sha256", "0" * 64)):
            bad = copy.deepcopy(data)
            bad["files"][0][field] = value
            issue(bad, name + ".json")
        issue(dict(data, build=65001), "wrongbuild.json")
        issue(dict(data, build=build), "samebuild.json")
        issue(dict(data, build=build-1), "previousbuild.json")
        for label in ("3.8.4", "0.4.0", "0.4.1", "0.4.2", "0.4.3", "0.4.3.1", "0.4.3.2", "0.4.4",
                      "0.4.4.1", "0.4.9", "0.4.10", "0.5.0", "0.5.0.1", "0.5.1", "0.5.1.1", "0.5.2",
                      "0.5.2.1", "0.5.3", "0.5.9", "0.5.10", "0.6.0", "0.6.0.1",
                      "0.6.1", "0.6.1.1", "0.6.2", "0.6.9", "0.6.10",
                      "0.7.0", "0.7.0.1", "0.7.1", "0.7.1.1", "0.7.2", "0.7.9", "0.7.10", "1.0.0.0"):
            issue(dict(data, version=label, file=f"Shadow-{label}-Windows-x64.zip"), label + ".json")
        print("Disposable signatures and %d entries ready." % len(data["files"]))

if __name__ == "__main__":
    main(*map(Path, sys.argv[1:]))
