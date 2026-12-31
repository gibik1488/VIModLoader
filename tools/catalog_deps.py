"""Build the read-only, file-only catalog bundle. No downloaded program is run."""
import base64
import json
import hashlib
from pathlib import Path, PurePosixPath
import struct
import tempfile
import urllib.request
import zipfile

BASE = Path(__file__).resolve().parents[1] / "ref" / "catalog"
RAW = "https://raw.githubusercontent.com/"
GIT = "https://github.com/"
FILES = {
    "README-1.md": ("https://git.gtahub.st/api/v1/repos/seven/homestead/contents/README.md?ref=f956ff0a6d9e1e9427e434c4215daea17246cb4e",
        "da6db02ace4c8c2edc9f3f60b0d417adfc63bd795df7b6cfc575103baa823402"),
    "README-2.md": ("https://raw.githubusercontent.com/ACDevkit/Kerosene/dc655208859110f9fb9e67a0ddb5a1341a30803a/README.md",
        "f652c662af65b80bf4a98d4d18db25a88c8ce81f0c78efccacb14b7a6563f012"),
    "README-3.md": ("https://raw.githubusercontent.com/eyedeuh/Fight-Club-VI/de8224a9b4a85540284a7bda5dcd4c8c753b3490/README.md",
        "c28993cf24d208a473931e9a007d7b706686e88c6f78335f37defada20d6ffc2"),
    "README-4.md": ("https://raw.githubusercontent.com/iDannyMZ/SuperGTA/0f332fe830dcc5b4dd81ab9638021e603a6d7e27/README.md",
        "4185c8d659735e6c9fc5b9c5656d7d8eedbbaf1093f6d8086b2759e6227b00e4"),
    "README-5.md": ("https://raw.githubusercontent.com/skicarver522/VI-Emotes/2e2627a74c9f79c37e92aacb7b745793f38c886d/README.md",
        "6c3a2d6fd4ed2e5467c5e133d23ee3b7ea7542bf081d498fb2cdf567763b181a"),
    "README-6.md": ("https://raw.githubusercontent.com/StackOwOFlow/GTAmari/6088e92449aa41988d31598fbb897a658837d3bc/README.md",
        "0bcc61a7fe817c4934a1eb59751d52dab2750e0178fa92f4a7d478e598cac53c"),
    "README-7.md": ("https://raw.githubusercontent.com/Sylvester404/VICEHUSTLING/c562c06e350b8e57487ffc8363b4a6dae9b579cb/README.md",
        "b621e5b4822f83904d864fbdfaeda2e2fc37e942ec291c46bf234a9f574364d1"),
    "README-8.md": ("https://raw.githubusercontent.com/Politohh/gta6-real-vehicles-pack/5e633666f41c14a0e35e13807a29acfec73d3a5a/README.md",
        "aced22f360d3634a623eafbd255819641ddcf433d16ed645a6027b3e6dcc1e42"),
    "yyjson.h": (RAW+"ibireme/yyjson/0.12.0/src/yyjson.h", "175867c5493a5df648cec566717fa1c29aa2f6096f5f0cf1efad0b65e1f6d7b3"),
    "yyjson.c": (RAW+"ibireme/yyjson/0.12.0/src/yyjson.c", "ac2e9bbb2e2d9149d90878d40506a1d624fa0b33c979a11b61075c54782c6d6a"),
    "picosha2.h": (RAW+"okdshin/PicoSHA2/v1.0.1/picosha2.h", "b13c180161ffac8d0adc81e033e493c409457c4d1258ab9781ac80579ba3bdd8"),
    "vise.zip": (GIT+"letilav0/VISE/releases/download/v1.2.5/VISE-Runner-Bundle-1.2.5-windows-x64.zip", "060867d6dd20eacb64e6b5ac77b8efaa1f78482935c7a5521ff3dd65cc79ad53"),
    "vicehook.zip": (GIT+"0x000NULL/vicehook/releases/download/v0.38.1/ViceHook-0.38.1-windows-x64.zip", "7c1ad35883c9d06b59e9238a6772ce161a09c485adcce8e7097673f35210977e"),
}

def fetch(name, url, expected):
    target = BASE / name
    if target.is_file() and hashlib.sha256(target.read_bytes()).hexdigest() == expected:
        return
    with tempfile.TemporaryDirectory(dir=BASE) as folder:
        part = Path(folder) / name
        sha = hashlib.sha256()
        request = urllib.request.Request(url, headers={"User-Agent": "VIModLoader-WebUI"})
        with urllib.request.urlopen(request, timeout=30) as src, part.open("xb") as dst:
            if name == "README-1.md":
                # Forgejo serves the raw text as Base64 in its contents API.
                block = base64.b64decode(json.loads(src.read(524288))["content"])
                sha.update(block)
                dst.write(block)
            while name != "README-1.md":
                block = src.read(65536)
                if not block:
                    break
                if dst.tell() + len(block) > 64*1024*1024:
                    raise ValueError("Unexpected size: "+name)
                sha.update(block)
                dst.write(block)
        if sha.hexdigest() != expected:
            raise ValueError("SHA-256 mismatch: "+name)
        part.replace(target)

def resources():
    seen = set()
    for source in ("vise.zip", "vicehook.zip"):
        with zipfile.ZipFile(BASE / source) as z:
            for info in sorted(z.infolist(), key=lambda i: i.filename):
                if info.is_dir():
                    continue
                path = PurePosixPath(info.filename)
                if path.is_absolute() or ".." in path.parts or "\\" in info.filename:
                    raise ValueError(info.filename)
                if source == "vicehook.zip":
                    if str(path) != "bin/ViceLua.asi":
                        continue
                    key = "ViceLua.asi"
                else:
                    relative = "/".join(path.parts[1:])
                    if relative != "plugins/vise-luau.asi" and not relative.startswith("scripts/lib/"):
                        continue
                    key = "VISE/"+relative
                if key.lower() in seen:
                    raise ValueError(key)
                seen.add(key.lower())
                data = z.read(info)
                name = key.encode()
                yield struct.pack("<HI", len(name), len(data)) + name + data
    if not {"vicelua.asi","vise/plugins/vise-luau.asi"} <= seen or not any(k.startswith("vise/scripts/lib/") for k in seen):
        raise ValueError("Incomplete runtime bundle")

def main():
    BASE.mkdir(parents=True, exist_ok=True)
    for name, args in FILES.items():
        fetch(name, *args)
    # Encode bytes, never interpolate Markdown into C++ source.
    with tempfile.TemporaryDirectory(dir=BASE) as folder:
        docs = Path(folder) / "docs.inc"
        with docs.open("w",encoding="ascii") as out:
            for i in range(1,9):
                doc=(BASE / ("README-%d.md" % i)).read_bytes()
                out.write('static const unsigned char readme%d[] = {\n' % i)
                for at in range(0,len(doc),24):
                    out.write(",".join(str(c) for c in doc[at:at+24])+",\n")
                out.write('0};\n')
        docs.replace(BASE / "docs.inc")
        part = Path(folder) / "runtime.pack"
        with part.open("xb") as dst:
            for item in resources():
                dst.write(item)
        part.replace(BASE / "runtime.pack")

if __name__ == "__main__":
    main()
