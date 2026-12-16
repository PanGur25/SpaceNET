"""Takes from the SpacerNET release everything that is not part of the sources.
Put SpacerNET.mod and spacer_net.ini of the release for Gothic 1 into original/ first.

For every game, Bin_G1, Bin_G1A and Bin_G2A next to this repository:
    SpaceNet.vdf           meshes and textures -> Data
    SPACENET.PATCH         engine patches      -> system
    obj/ZWE_CONTROLLER.DLL  goes inside SpaceNet.exe
Gothic 1 and 2 only:
    spacer_net.ini          settings            -> system

The VDF has no SYSTEM folder: the DLLs are inside the exe.
"""
import os, re, struct

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.dirname(HERE)      # Bin_* are next to the repository, not inside
HEADER, ENTRY = 296, 80      # VDFS: comment 256, signature 16, six u32
DIRECTORY, LAST = 0x80000000, 0x40000000

mod = open(os.path.join(HERE, "original", "SpacerNET.mod"), "rb").read()
ROOT = struct.unpack_from("<I", mod, 288)[0]


def read(i):
    """Folder as a list of (name, attributes, bytes or nested list)."""
    out = []
    while True:
        at = ROOT + i * ENTRY
        name = mod[at:at + 64]
        offset, size, kind, attr = struct.unpack_from("<4I", mod, at + 64)
        out.append((name, attr, read(offset) if kind & DIRECTORY else mod[offset:offset + size]))
        if kind & LAST:
            return out
        i += 1


def count(folder):
    return sum(1 + (count(c) if isinstance(c, list) else 0) for _, _, c in folder)


tree = read(0)
system = next(c for n, _, c in tree if n.strip() == b"SYSTEM")
patch = next(c for n, _, c in system if n.strip() == b"SPACERNET.PATCH")
autorun = next(c for n, _, c in system if n.strip() == b"AUTORUN")
controller = next(c for n, _, c in autorun if n.strip() == b"ZWE_CONTROLLER.DLL")
tree = [e for e in tree if e[0].strip() != b"SYSTEM"]

total = count(tree)
table = [None] * total
data = bytearray()
base = HEADER + total * ENTRY
free = files = 0


def write(folder):
    global free, files
    first, free = free, free + len(folder)
    for k, (name, attr, content) in enumerate(folder):
        last = LAST if k == len(folder) - 1 else 0
        if isinstance(content, list):
            table[first + k] = name + struct.pack("<4I", write(content), 0, DIRECTORY | last, attr)
        else:
            table[first + k] = name + struct.pack("<4I", base + len(data), len(content), last, attr)
            data.extend(content)
            files += 1
    return first


write(tree)
stamp = struct.unpack_from("<I", mod, 280)[0]
head = mod[:272] + struct.pack("<6I", total, files, stamp, len(data), HEADER, ENTRY)
ini = open(os.path.join(HERE, "original", "spacer_net.ini"), "rb").read()
ini = re.sub(rb"(?m)^Authors=[^\r\n]*", b"Authors=PanGur", ini)
ini = re.sub(rb"(?m)^VDF=[^\n]*\n", b"", ini)            # no mod to load; GothicStarter lists every ini with this line
ini = re.sub(rb"(?m)^((?:openLastZen|zenz)Path = )[^\r\n]*", rb"\1", ini)

ini = re.sub(rb"(?m)^(Title|Description|Icon)=Spacer\.?NET", rb"\1=SpaceNet", ini)
ini2 = re.sub(rb"(?m)^Description=[^\r\n]*", b"Description=SpaceNet - A world Editor for Gothic 2 Night of the Raven", ini)

common = [("SpaceNet.vdf", head + b"".join(table) + data), ("SPACENET.PATCH", patch),
          (os.path.join("obj", "ZWE_CONTROLLER.DLL"), controller)]
for folder, blobs in (("Bin_G1", common + [("spacer_net.ini", ini)]), ("Bin_G1A", common),
                      ("Bin_G2A", common + [("spacer_net.ini", ini2)])):
    os.makedirs(os.path.join(OUT, folder, "obj"), exist_ok=True)
    for name, blob in blobs:
        open(os.path.join(OUT, folder, name), "wb").write(blob)
        print(os.path.join(folder, name), len(blob))
print(files, "files in the VDF")
