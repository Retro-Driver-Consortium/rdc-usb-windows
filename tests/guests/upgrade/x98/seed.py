"""Prepare a private logon overlay and the three MBR FAT32 fixture images.

Run on the staging host with WSL, mtools, dosfstools and the existing
staged ntfs-3g/hivex tools. The queue hosts only need the generated files.
"""
import argparse
from hashlib import file_digest, sha256
import json
from pathlib import Path
import re
import struct
import subprocess
import tempfile


def run(*args, data=None):
    return subprocess.run(args, input=data, stdout=subprocess.PIPE, check=True).stdout


def linux(path):
    return run("wsl", "--exec", "wslpath", "-a", str(path.resolve())).decode().strip()


def wsl(*args, data=None):
    return run("wsl", "--exec", *args, data=data)


def partition(raw, ntfs=False, active=False):
    with raw.open("rb") as f:
        mbr = f.read(512)
    if mbr[510:] != b"\x55\xaa":
        raise ValueError("missing MBR")
    slot = 446
    if ntfs:
        # Modern MBR bases can have a separate System Reserved volume.
        ntfs_slots = [i for i in range(446, 510, 16)
                      if mbr[i + 4] == 7 and (not active or mbr[i] == 0x80)]
        if not ntfs_slots:
            raise ValueError("no MBR NTFS partition")
        slot = max(ntfs_slots, key=lambda i: struct.unpack_from("<I", mbr, i + 12)[0])
    offset, count = struct.unpack_from("<II", mbr, slot + 8)
    if not offset or not count or (offset + count) * 512 > raw.stat().st_size:
        raise ValueError("invalid first partition")
    return offset * 512, count * 512


def add_winini(text):
    section = re.search(rb"(?im)^\[windows\][^\r\n]*\r?\n", text)
    if section is None:
        raise ValueError("WIN.INI has no [windows] section")
    rest = text[section.end():]
    next_section = re.search(rb"(?m)^\[", rest)
    end = next_section.start() if next_section else len(rest)
    current = rest[:end]
    entry = re.search(rb"(?im)^run[ \t]*=[^\r\n]*", current)
    boot = rb"C:\X98BOOT.EXE"
    if boot.lower() in current.lower():
        raise ValueError("WIN.INI already starts the probe")
    if entry:
        pos = section.end() + entry.end()
        return text[:pos] + (b" " if current[entry.start():entry.end()].split(b"=", 1)[1].strip()
                             else b"") + boot + text[pos:]
    return text[:section.end()] + b"run=" + boot + b"\r\n" + rest


def seed9x(raw, probe, work):
    offset, _ = partition(raw)
    image = linux(raw) + "@@" + str(offset)
    winini = work / "WIN.INI"
    ini_paths = ("::WINDOWS/WIN.INI", "::WIN95/WIN.INI")
    for ini_path in ini_paths:
        try:
            original = wsl("mtype", "-i", image, ini_path)
            break
        except subprocess.CalledProcessError:
            if ini_path == ini_paths[-1]:
                raise
    winini.write_bytes(add_winini(original))
    wsl("mcopy", "-o", "-i", image, linux(winini), ini_path)
    wsl("mcopy", "-n", "-i", image, linux(probe), "::X98BOOT.EXE")
    if (wsl("mtype", "-i", image, "::X98BOOT.EXE") != probe.read_bytes() or
            wsl("mtype", "-i", image, ini_path) != winini.read_bytes()):
        raise ValueError("FAT startup readback differs")


class Ntfs:
    def __init__(self, tools, raw, work, active=False):
        self.tools = linux(tools)
        self.offset, self.size = partition(raw, ntfs=True, active=active)
        if self.offset % 512 or self.size % 512:
            raise ValueError("NTFS partition is not sector aligned")
        self.filename = work / "volume.raw"
        self.volume = linux(self.filename)
        self.raw = raw
        with self.filename.open("xb"):
            pass
        run("fsutil", "sparse", "setflag", str(self.filename))
        transfer_partition(self.raw, self.filename, self.offset, self.size)

    def tool(self, name, *args, data=None):
        folder = "sbin" if name == "ntfscp" else "bin"
        return wsl("env", "LD_LIBRARY_PATH=" + self.tools + "/lib/x86_64-linux-gnu",
                   self.tools + f"/{folder}/{name}", *args, data=data)

    def names(self, path):
        return {s.lower(): s for s in self.tool("ntfsls", "-a", "-s", "-p", path,
                                                self.volume).decode().splitlines()}

    def put(self, source, path):
        self.tool("ntfscp", self.volume, linux(source), path)
        if self.tool("ntfscat", self.volume, path) != source.read_bytes():
            raise ValueError("NTFS readback differs at " + path)

    def hive(self, file, key, command, write=False):
        opts = ["-w"] if write else []
        return self.tool("hivexsh", *opts, linux(file),
                         data=(f"cd {key}\n{command}\n").encode("ascii")).decode()

    def set_dword(self, file, key, name, number):
        # hivexsh setval replaces all values in a key. Preserve every existing
        # value, including strings and binary values, in its input grammar.
        values = {}
        for line in self.hive(file, key, "lsval").splitlines():
            k, v = re.fullmatch(r'(?:"([^"]*)"|@)=(.*)', line).groups()
            if v.startswith('"'):
                v = "string:" + re.sub(r"\\(.)", r"\1", v[1:-1])
            elif v.startswith("dword:"):
                v = "dword:0x" + v[6:]
            elif v.startswith('str(2):"'):
                raw = (re.sub(r"\\(.)", r"\1", v[8:-1]) + "\0").encode("utf-16-le")
                v = "hex:2:" + raw.hex(",")
            else:
                kind, data = re.fullmatch(r"hex(?:\(([0-9a-f]+)\))?:(.*)", v).groups()
                v = f"hex:{int(kind, 16) if kind else 3}:{data}"
            values[k or "@"] = v
        values[name] = f"dword:0x{number:08x}"
        body = "\n".join(part for pair in values.items() for part in pair)
        self.hive(file, key, f"setval {len(values)}\n{body}\ncommit", write=True)
        if f'"{name}"=dword:{number:08x}' not in self.hive(file, key, "lsval").splitlines():
            raise ValueError("hive readback differs at " + key)

    def case_path(self, *parts):
        path = ""
        for name in parts:
            path += "/" + self.names(path or "/")[name.lower()]
        return path

    def finish(self):
        transfer_partition(self.raw, self.filename, self.offset, self.size, write_back=True)


def transfer_partition(raw, volume, offset, size, write_back=False):
    """Move partition bytes on the Windows host. Only changed blocks
    are written back to the private raw disk after the NTFS edit."""
    block_size = 4 << 20
    zeros = bytes(block_size)
    with raw.open("r+b" if write_back else "rb") as disk, volume.open("r+b") as part:
        if not write_back:
            part.truncate(size)
        for pos in range(0, size, block_size):
            length = min(block_size, size - pos)
            disk.seek(offset + pos)
            current = disk.read(length)
            if len(current) != length:
                raise ValueError("short base NTFS partition")
            if not write_back:
                if current != zeros[:length]:
                    part.seek(pos)
                    part.write(current)
                continue
            updated = part.read(length)
            if len(updated) != length:
                raise ValueError("short edited NTFS partition")
            if updated != current:
                disk.seek(offset + pos)
                disk.write(updated)


def seednt(raw, probe, work, tools, guest):
    fs = Ntfs(tools, raw, work)
    if "x98boot.exe" in fs.names("/"):
        raise ValueError("base already holds the probe")
    fs.put(probe, "/X98BOOT.EXE")
    if guest in ("764", "1064"):
        # These bases autologon as administrators. Suppress the elevation
        # consent on this private overlay so neither Setup nor bcdedit needs
        # a host keyboard event. Keep UAC enabled so Setup uses its usual
        # elevation path.
        root = "WINDOWS"
        path = fs.case_path(root, "system32", "config", "software")
        hive = work / "SOFTWARE"
        hive.write_bytes(fs.tool("ntfscat", fs.volume, path))
        fs.set_dword(hive, r"\Microsoft\Windows\CurrentVersion\Policies\System",
                     "ConsentPromptBehaviorAdmin", 0)
        fs.put(hive, path)
    system = fs.names("/")
    if "programdata" in system:
        startup = fs.case_path("ProgramData", "Microsoft", "Windows", "Start Menu", "Programs", "Startup")
    else:
        startup = fs.case_path("Documents and Settings", "All Users", "Start Menu", "Programs", "Startup")
    if "x98boot.cmd" in fs.names(startup):
        raise ValueError("base already has the startup command")
    cmd = work / "X98BOOT.CMD"
    cmd.write_bytes(b"@echo off\r\nC:\\X98BOOT.EXE\r\n")
    fs.put(cmd, startup + "/X98BOOT.CMD")
    fs.finish()
    if guest == "764":
        boot = work / "system"
        boot.mkdir()
        system_fs = Ntfs(tools, raw, boot, active=True)
        normal_boot(system_fs, boot)
        system_fs.finish()


def normal_boot(fs, work):
    bcd = work / "BCD"
    path = fs.case_path("Boot", "BCD")
    bcd.write_bytes(fs.tool("ntfscat", fs.volume, path))
    default_key = r"\Objects\{9dea862c-5cdd-4e70-acc1-f32b344d4795}\Elements\23000003"
    default = re.fullmatch(r'"Element"="(\{[0-9a-fA-F-]{36}\})"', fs.hive(bcd, default_key, "lsval").strip())
    if not default:
        raise ValueError("default BCD loader not read")
    elements = rf"\Objects\{default[1]}\Elements"
    # BCD library boolean 0x16000040 is the advancedoptions setting.
    if "16000040" not in fs.hive(bcd, elements, "ls").splitlines():
        return
    key = elements + r"\16000040"
    before = fs.hive(bcd, key, "lsval").strip()
    if before == '"Element"=hex(3):00':
        return
    if before != '"Element"=hex(3):01':
        raise ValueError("BCD advancedoptions has an unexpected value")
    fs.hive(bcd, key, "setval 1\nElement\nhex:3:00\ncommit", write=True)
    if fs.hive(bcd, key, "lsval").strip() != '"Element"=hex(3):00':
        raise ValueError("BCD advancedoptions readback differs")
    fs.put(bcd, path)


def fixture(path, marker, label, signature):
    start, sectors = 2048, 131072
    mbr = bytearray(512)
    struct.pack_into("<I", mbr, 440, signature)
    # CHS entries describe LBA 2048 and the saturated end of the partition.
    mbr[446:454] = bytes((0, 32, 33, 0, 0x0C, 254, 255, 255))
    struct.pack_into("<II", mbr, 454, start, sectors)
    mbr[510:] = b"\x55\xaa"
    with path.open("xb") as f:
        f.write(mbr)
        f.truncate((start + sectors) * 512)
    image = linux(path)
    wsl("/usr/sbin/mkfs.fat", "-F", "32", "-s", "1", "-h", str(start), "-n", label,
        "-i", f"{signature:08x}", "--offset", str(start), image)
    with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
        source = Path(tmp) / marker
        source.write_bytes((label + "\r\n").encode("ascii"))
        wsl("mcopy", "-i", image + "@@1048576", linux(source), "::" + marker)
        if wsl("mtype", "-i", image + "@@1048576", "::" + marker) != source.read_bytes():
            raise ValueError("fixture readback differs")


DELTA_BLOCK = 1 << 20


def blocks(raw):
    with raw.open("rb") as f:
        yield from iter(lambda: f.read(DELTA_BLOCK), b"")


def write_delta(qimg, qio, base, raw, before, overlay, work):
    cluster = 65536
    sparse = work / "delta.raw"
    run(qimg, "create", "-f", "raw", str(sparse), str(raw.stat().st_size))
    run("fsutil", "sparse", "setflag", str(sparse))
    zero_clusters = []
    with sparse.open("r+b") as output:
        for i, (block, previous) in enumerate(zip(blocks(raw), before, strict=True)):
            if sha256(block).digest() == previous:
                continue
            offset = i * DELTA_BLOCK
            for j in range(0, len(block), cluster):
                piece = block[j:j + cluster]
                if piece != bytes(len(piece)):
                    output.seek(offset + j)
                    output.write(piece)
                else:
                    zero_clusters.append((offset + j, len(piece)))
    run(qimg, "convert", "-f", "raw", "-O", "qcow2", "-o", f"cluster_size={cluster}",
        str(sparse), str(overlay))
    base_format = "raw" if base.suffix.lower() == ".img" else "qcow2"
    run(qimg, "rebase", "-u", "-f", "qcow2", "-F", base_format, "-b", str(base), str(overlay))
    # A hole in the delta inherits its base. Changed blocks explicitly
    # cover their zero clusters too, including clusters the converter skips.
    for first in range(0, len(zero_clusters), 100):
        commands = [arg for offset, length in zero_clusters[first:first + 100]
                    for arg in ("-c", f"write -q -z {offset} {length}")]
        run(qio, "-f", "qcow2", *commands, str(overlay))


def make_seed(args):

    def digest(path):
        with path.open("rb") as f:
            return file_digest(f, "sha256").hexdigest()

    base = args.base.resolve()
    with tempfile.TemporaryDirectory(dir=args.out.parent, prefix="seed-") as tmp:
        work = Path(tmp)
        raw = work / "base.raw"
        run(args.qimg, "convert", "-O", "raw", str(base), str(raw))
        before = [sha256(block).digest() for block in blocks(raw)]
        if args.guest in ("98se", "me", "98fe", "95rtm", "95osr2"):
            seed9x(raw, args.probe, work)
        else:
            seednt(raw, args.probe, work, args.nt_tools, args.guest)
        overlay = work / "seed.qcow2"
        write_delta(args.qimg, args.qio, base, raw, before, overlay, work)
        run(args.qimg, "check", str(overlay))
        run(args.qimg, "compare", str(raw), str(overlay))
        receipt = dict(guest=args.guest, base_sha256=digest(base), probe_sha256=digest(args.probe),
                       seed_sha256=digest(overlay))
        overlay.replace(args.out)
        args.out.with_suffix(".json").write_text(json.dumps(receipt, indent=2) + "\n", encoding="ascii")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    commands = p.add_subparsers(dest="command", required=True)
    s = commands.add_parser("overlay")
    s.add_argument("--guest", required=True)
    s.add_argument("--base", type=Path, required=True)
    s.add_argument("--probe", type=Path, required=True)
    s.add_argument("--out", type=Path, required=True)
    s.add_argument("--nt-tools", type=Path)
    s.add_argument("--qimg", default="qemu-img")
    s.add_argument("--qio", default="qemu-io")
    f = commands.add_parser("fixtures")
    f.add_argument("out", type=Path)
    a = p.parse_args()
    if a.command == "overlay":
        make_seed(a)
    else:
        a.out.mkdir(parents=True, exist_ok=True)
        fixture(a.out / "uas.img", "UAS.TAG", "X98UAS", 0x98A50001)
        fixture(a.out / "bot.img", "BOT.TAG", "X98BOT", 0x98A50002)
        fixture(a.out / "evidence.img", "X98OUT.TAG", "X98OUT", 0x98A50003)


if __name__ == "__main__":
    main()
