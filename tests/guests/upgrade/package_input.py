"""Validate release archives and identify their driver files."""
import hashlib
from pathlib import Path
import re
import ssl
import struct
import zipfile


def digest(data):
    return hashlib.sha256(data).hexdigest()


def certificate_thumbprint(data):
    if data.startswith(b"-----BEGIN CERTIFICATE-----"):
        data = ssl.PEM_cert_to_DER_cert(data.decode("ascii"))
    return hashlib.sha1(data).hexdigest()


def file_sha(path):
    hasher = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1 << 20), b""):
            hasher.update(block)
    return hasher.hexdigest()


def drops_game_pad(inventory):
    """A package with no game pad file at all; a part of the set is not that."""
    return not any(path.startswith("usbdrv/gamepad/") for path in inventory)


def unchanged_files(paths, previous, candidate, carried=None):
    """carried: every file of the candidate, where candidate lists a part of them."""
    from profiles import release_path

    # The game pad driver is no longer carried (design record 0288): its files are no
    # candidate's to replace, so they say nothing about whether the rest changed.
    if drops_game_pad(candidate if carried is None else carried):
        paths = tuple(path for path in paths if not path.startswith("usbdrv/gamepad/"))
    if all(path in previous and previous[path] == candidate.get(release_path(path, candidate))
           for path in paths):
        return paths
    return ()


def qemu_controller(image):
    flavours = set(re.findall(rb"RDCUXHCI_FLAVOUR_([A-Z]+)", image))
    if len(flavours) > 1:
        raise ValueError("mixed controller build flavours")
    return flavours == {b"QEMU"}


def controller_problem(image, label):
    try:
        qemu = qemu_controller(image)
    except ValueError as exc:
        return f"{label}: {exc}"
    if qemu:
        return f"{label} uses the QEMU build; normal Setup requires RELEASE drivers"
    return None


def package_problem(package, controller_image, label):
    if controller_image in package.inventory:
        return controller_problem(package.read(controller_image), label)
    return None


def plan_warnings(plan):
    from profiles import drivers, release_path, replacement_files

    legs = [leg for leg in plan["legs"] if "previous" in leg["needs"]]
    if not legs or not plan["previous"]:
        return
    previous = Path(plan["previous"]["path"])
    candidate = Path(plan["candidate"]["path"])
    with Package(previous) as old:
        leg_paths = {leg["id"]: replacement_files(leg["id"], old) for leg in legs}
        roles = {path for paths in leg_paths.values() for path in paths}
        old_hashes = {path: digest(old.read(path)) for path in roles if path in old.inventory}
        old_problems = {leg["id"]: package_problem(old, drivers(leg["id"])[0].image, "previous")
                        for leg in legs}
        problems = {}
        if candidate.is_dir():
            paths = {path.relative_to(candidate).as_posix().lower(): path
                     for path in candidate.rglob("*") if path.is_file()}
            resolved = {release_path(path, paths) for path in roles}
            inventory = {path: file_sha(paths[path]) for path in resolved if path in paths}
            carried = paths
            for leg in legs:
                image = paths.get(drivers(leg["id"])[0].image)
                if image:
                    problems[leg["id"]] = controller_problem(image.read_bytes(), "candidate")
        else:
            with Package(candidate) as new:
                problems = {leg["id"]: package_problem(new, drivers(leg["id"])[0].image, "candidate")
                            for leg in legs}
                resolved = {release_path(path, new.inventory) for path in roles}
                inventory = {path: digest(new.read(path)) for path in resolved if path in new.inventory}
                carried = new.inventory
        for leg in legs:
            problem = old_problems[leg["id"]] or problems.get(leg["id"])
            if problem:
                yield f'{leg["id"]}: {problem}'
                continue
            same = unchanged_files(leg_paths[leg["id"]], old_hashes, inventory, carried)
            if same:
                yield f'{leg["id"]}: candidate does not differ from previous for ' + ", ".join(same)


def archive_matches(path, expected):
    if file_sha(path) == expected:
        return True
    # The gate identifies an input directory by its content listing.
    with zipfile.ZipFile(path) as archive:
        entries = [(info.filename, digest(archive.read(info)))
                   for info in archive.infolist() if not info.is_dir()]
    listing = (f"{name}\0{sha}\n" for name, sha in sorted(entries))
    return digest("".join(listing).encode("utf-8")) == expected


def inf_version(data):
    encoding = "utf-16" if data.startswith((b"\xff\xfe", b"\xfe\xff")) else "cp1252"
    match = re.search(r"^[ \t]*DriverVer[ \t]*=[ \t]*([^;\r\n]+)",
                      data.decode(encoding), re.I | re.M)
    return re.sub(r"\s+", "", match[1]) if match else None


def image_version(data):
    # Some shipped images have no VS_FIXEDFILEINFO version resource.
    tag = b"\xbd\x04\xef\xfe\x00\x00\x01\x00"
    start = data.find(tag)
    if start < 0 or len(data) < start + 52:
        return None
    ms, ls = struct.unpack_from("<II", data, start + 8)
    return (ms >> 16, ms & 65535, ls >> 16, ls & 65535)


class Package:
    def __init__(self, path):
        self.zip = zipfile.ZipFile(path)
        try:
            self.members = {}
            for entry in self.zip.infolist():
                if entry.is_dir():
                    continue
                name = entry.filename
                parts = name.split("/")
                if any(not p or p in (".", "..") or p.endswith((".", " ")) or
                       re.search(r'[<>:"\\|?*\x00-\x1f]', p) or
                       re.fullmatch(r"(?:con|prn|aux|nul|com[1-9]|lpt[1-9])(?:\..*)?", p, re.I)
                       for p in parts):
                    raise ValueError(f"unsafe ZIP path {name}")
                key = name.lower()
                if key in self.members:
                    raise ValueError(f"duplicate ZIP path {name}")
                self.members[key] = name
            manifests = [n for n in self.members if n.split("/")[-1] == "sha256.txt"]
            if len(manifests) != 1:
                raise ValueError("expected one SHA256.TXT")
            manifest = manifests[0]
            self.prefix = manifest[:-len("sha256.txt")]
            self.manifest = self.zip.read(self.members[manifest])
            self.inventory = {}
            for line in self.manifest.decode("utf-8-sig").splitlines():
                match = re.fullmatch(r"([0-9a-fA-F]{64})  (.+)", line)
                if not match:
                    raise ValueError("malformed SHA256.TXT line")
                code, name = match.groups()
                name = name.replace("\\", "/").lower()
                if name in self.inventory or self.prefix + name not in self.members:
                    raise ValueError(f"invalid SHA256.TXT entry {name}")
                self.inventory[name] = code.lower()
            if not self.inventory:
                raise ValueError("empty SHA256.TXT")
        except Exception:
            self.zip.close()
            raise

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.zip.close()

    def read(self, path):
        name = path.lower()
        data = self.zip.read(self.members[self.prefix + name])
        if digest(data) != self.inventory[name]:
            raise ValueError(f"SHA256.TXT differs from {path}")
        return data

    def extract(self, root):
        root.mkdir()
        for name in self.inventory:
            rel = self.members[self.prefix + name][len(self.prefix):]
            path = root.joinpath(*rel.split("/"))
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(self.read(name))
        (root / "SHA256.TXT").write_bytes(self.manifest)
