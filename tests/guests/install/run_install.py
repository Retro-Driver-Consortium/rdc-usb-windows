"""Run one fresh-install leg from a guest gate stage."""
import argparse
import hashlib
import json
import os
from pathlib import Path, PureWindowsPath
import re
import shutil
import subprocess
import sys
import zipfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from judge import judge_leg, read_json, rig_directory


def save(path, record):
    temporary = path.with_suffix(".tmp")
    temporary.write_text(json.dumps(record, indent=2) + "\n", encoding="ascii")
    temporary.replace(path)


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def require_hash(path, expected):
    actual = digest(path)
    if actual != expected:
        raise ValueError(f"{path} SHA-256 {actual}, expected {expected}")
    return actual


def prepare_package(candidate, package):
    with zipfile.ZipFile(candidate) as archive:
        seen = set()
        for member in archive.infolist():
            path = PureWindowsPath(member.filename)
            key = str(path).casefold()
            if path.anchor or not path.parts or key in seen or any(
                    part == ".." or ":" in part or part.endswith((" ", "."))
                    for part in path.parts):
                raise ValueError(f"unsafe or duplicate ZIP path: {member.filename}")
            seen.add(key)
        archive.extractall(package)
    cert = package / "nt-x64/rdcutest.cer"
    (package / "rdcutest.cer").write_bytes(cert.read_bytes())
    members = sorted(path for path in package.rglob("*") if path.is_file()
                     and path.relative_to(package).as_posix().casefold() != "package.txt")
    (package / "PACKAGE.TXT").write_text(
        "".join(f"{digest(path)}  {path.relative_to(package).as_posix()}\n" for path in members),
        encoding="ascii", newline="\r\n")


def qemu_tools_ready(qemu):
    """The rigs use qemu-img.exe beside QEMU, else qemu-img on PATH: check exactly that."""
    img = qemu.with_name("qemu-img.exe")
    if img.exists():
        # run_e0.py takes this path whenever it exists, so it has to be the program.
        return qemu.is_file() and img.is_file()
    return qemu.is_file() and bool(shutil.which("qemu-img"))


def command_for(leg, stage, work, site, port, candidate):
    guests = stage / "guests"
    base = Path(site["bases"]) / leg["bases"][0]
    # The site names the QEMU executable (the other suites) or the folder that holds it.
    qemu = Path(site["qemu"])
    if qemu.suffix.lower() != ".exe":
        qemu = qemu / "qemu-system-x86_64.exe"
    tools = site.get("tools", {})
    rig = leg["rig"]
    python = [sys.executable, "-B", "-I", "-u"]
    media = []
    if "cdrom" in leg:
        filename, _ = leg["cdrom"]
        cdrom = Path(site.get("isos", {}).get(leg["os"], base.with_name(filename)))
        media = ["--cdrom", str(cdrom)]
    common = ["--base", str(base), "--qemu", str(qemu), "--port", str(port)]
    options = ["--guest", leg["profile"], *common, "--package", str(work / "package"),
               "--work", str(work / rig)]
    if rig == "treefreeze":
        command = [*python, str(HERE / "fresh_uas.py"), "--rig", str(guests / rig),
                   "--assets", tools["install-uas-assets"], "--leg", leg["profile"],
                   *common, *media, "--work", str(rig_directory(work, leg)),
                   "--package", str(candidate)]
    elif rig == "matrix":
        command = [*python, str(guests / "matrix/run_matrix.py"), "one", *options, *media,
                   "--e0cm", tools["install-e0cm"], "--rdcudev", tools["install-rdcudev"],
                   "--flavour", "release"]
        if "install-e0help" in tools:
            command += ["--e0help", tools["install-e0help"]]
        if leg["binding"] == "xhci98":
            command += ["--xhci98", tools["install-xhci98"]]
    else:
        command = [*python, str(guests / "installer/inst_run.py"), *options,
                   "--bin", tools["install-rdcudev"]]
        if leg.get("signing_ignore"):
            command.append("--signing-ignore")
        if leg["binding"] == "usbxhci":
            command += ["--name", "default", "--short"]
    if leg.get("uas_copy"):
        command.append("--uas-copy")
    return command, base, qemu, Path(media[1]) if media else None


def run(args, leg, result):
    inputs = read_json(args.stage / "inputs/inputs.json")
    original = inputs["candidate"]
    name = PureWindowsPath(original["path"]).name
    expected = inputs["candidate_sha256"]
    result.update(archive=name, archive_sha256=expected, candidate_sha256=expected)
    if (inputs["schema"] != 1 or inputs["previous"] is not None
            or inputs["previous_sha256"] is not None or original.get("folder", False)
            or not name.lower().endswith(".zip") or original["file"] != "candidate.zip"
            or not re.fullmatch(r"[0-9a-f]{64}", expected)
            or original["zip_sha256"] != expected or original["sha256"] != expected):
        raise ValueError("expected one signed candidate ZIP in staged inputs")
    candidate = args.stage / "inputs/candidate.zip"
    site = read_json(args.stage / "site.json")
    placement = site["placement"]
    if placement != leg["machine"] and leg["id"] not in site.get("placement_overrides", []):
        raise ValueError("staged placement does not select this leg")
    sys.path.insert(0, str(args.stage / "guests"))
    from qemuguest import placement_accel
    accel = placement_accel(placement, leg["os"], leg["id"], site)
    command, base, qemu, cdrom = command_for(
        leg, args.stage, args.work, site, args.port, candidate)
    print(f"RDCU_QEMU_ACCEL={accel}")
    print(subprocess.list2cmdline(command), flush=True)
    if args.dry_run:
        return 0
    steps = result["steps"]
    steps["candidate"] = {"sha256": require_hash(candidate, expected)}
    steps["base"] = {"file": base.name, "sha256": require_hash(base, leg["base_sha256"])}
    if cdrom is not None:
        steps["cdrom"] = {"file": cdrom.name, "sha256": require_hash(cdrom, leg["cdrom"][1])}
    if not qemu_tools_ready(qemu):
        raise FileNotFoundError(f"QEMU {qemu} missing, or no qemu-img beside it or on PATH")
    if leg["rig"] != "treefreeze":
        prepare_package(candidate, args.work / "package")
    receipt = steps["rig"] = {
        "command": command, "evidence": rig_directory(args.work, leg).relative_to(args.work).as_posix()
    }
    save(args.work / "result.json", result)
    env = dict(os.environ, RDCU_QEMU_ACCEL=accel)
    receipt["exit"] = subprocess.run(command, env=env, check=False).returncode
    save(args.work / "result.json", result)
    if leg["rig"] == "matrix" and (rig_directory(args.work, leg) / "result.json").is_file():
        receipt["summary_exit"] = subprocess.run(
            [sys.executable, "-B", "-I", str(args.stage / "guests/matrix/run_matrix.py"),
             "summary", "--work", str(args.work / "matrix")], env=env, check=False).returncode
    verdict = judge_leg(leg, args.work, expected, None)
    result.update(checks=verdict["checks"], flakes=verdict["flakes"])
    if verdict["verdict"] == "PASS":
        result["result"] = "PASS"
        return 0
    result["result"] = "FAIL: " + verdict["reason"]
    return 1 if verdict["verdict"] == "FAIL" else 4


def main():
    definitions = read_json(HERE / "suite.json")
    legs = {leg["id"]: leg for leg in definitions["legs"]}
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("leg", choices=legs)
    parser.add_argument("--stage", required=True, type=Path)
    parser.add_argument("--work", required=True, type=Path)
    parser.add_argument("--port", required=True, type=int, choices=range(5900, 65517),
                        metavar="5900..65516")
    parser.add_argument("--dry-run", "--print", action="store_true")
    args = parser.parse_args()
    args.stage, args.work = args.stage.resolve(), args.work.resolve()
    leg = legs[args.leg]
    record = dict(schema=1, leg=args.leg, checks={}, flakes=[], candidate_sha256=None,
                  previous_sha256=None, steps={}, archive=None, archive_sha256=None,
                  guest_os=leg["guest_os"], guest_arch=leg["guest_arch"], install_path=leg["note"],
                  result="FAIL: rig did not complete")
    if not args.dry_run:
        args.work.mkdir(parents=True, exist_ok=False)
    try:
        return run(args, leg, record)
    except (OSError, ValueError, TypeError, KeyError, zipfile.BadZipFile) as error:
        record["result"] = f"FAIL: {error}"
        print(error, file=sys.stderr)
        return 4
    finally:
        if not args.dry_run:
            save(args.work / "result.json", record)


if __name__ == "__main__":
    sys.exit(main())
