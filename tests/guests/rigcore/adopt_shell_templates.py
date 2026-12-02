"""Adopt shell crops after a maintainer confirms the emulator evidence."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys

# Support direct invocation from the repository root.
if __package__ in (None, ""):
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import qemuguest
from capture_shell_template import require_capture_size, sweetlow_candidate, vista_menu_closed
from rigcore.shutdown import clean_guest
from rigcore.templates import screens


SCHEMA = "rigcore-shell-capture-1"
SWEETLOW_PROFILE = "98se-sl"
SWEETLOW_FIRST = "first-desktop.png"
SWEETLOW_STATE = "capture-state.json"
SWEETLOW_SETTLE_SECONDS = 8
SWEETLOW_MISSING = "WITHHELD 98se-sl setup pending live desktop adoption."
BASES = {
    SWEETLOW_PROFILE: ("win98-sweetlow-base.qcow2",
                       "cbfc326844dcaad0b3e9cc2613220c0f5d3d43657b9bf7dba091eb6d3ba037d9"),
    "vista": ("vista-base.qcow2",
              "d541695b620f89b5d50c1ad928e468ba3adcb61c06a80d7daaea08ad4ad154e1"),
    "vista64": ("vista-x64-base.qcow2",
                "a4fdce65465046170b2dfc302d42db4db63336ab2be073345440be9331825ff6"),
    "8164": ("win81-x64-base.qcow2",
             "21286c1aa5a9c38c66253f0ba9cf4d88feaf5563e19f964d206ab00853175bc1"),
}
DESKTOP_FRAME = "verification-desktop.png"
MENU_FRAME = "verification-menu.png"
VISTA64_CANDIDATE = "vista64-desktop-UNVERIFIED.png"
VISTA_MISSING = "MISSING Vista Start-search"
WINX_MISSING = "MISSING 8.1 Win+X"


def crop_names(profile):
    if profile == SWEETLOW_PROFILE:
        return [screens.SWEETLOW_DESKTOP + ".png"]
    kind = screens.SHELL_MENU_TEMPLATES.get(profile)
    if kind not in screens.SHELL_MENU_BOXES:
        raise ValueError("missing menu layout for capture profile: " + profile)
    names = [kind + ".png"]
    if profile == "vista64":
        names.append("desktop-vista64.png")
    return names


def evidence_names(profile):
    names = [*crop_names(profile), DESKTOP_FRAME, "base-state.json", "qemu.log"]
    if profile == SWEETLOW_PROFILE:
        return names + [SWEETLOW_FIRST, SWEETLOW_STATE]
    names.append(MENU_FRAME)
    if profile == "vista64":
        names.append(VISTA64_CANDIDATE)
    return names


def verified_evidence(run):
    receipt = run / "result.json"
    if receipt.resolve().parent != run:
        raise ValueError("result.json resolves outside the run directory")
    result = json.loads(receipt.read_bytes())
    if not isinstance(result, dict):
        raise ValueError("expected a capture result object")
    profile = result.get("profile")
    if not isinstance(profile, str) or profile not in BASES:
        raise ValueError("unknown capture profile")
    if (result.get("schema") != SCHEMA or result.get("status") != "PASS"
            or result.get("desktop_gate") != "matched"
            or (profile != SWEETLOW_PROFILE and result.get("menu_reopened") is not True)
            or result.get("shutdown") != "guest-shutdown"
            or result.get("base_sha256") != BASES[profile][1]
            or (profile in ("vista64", SWEETLOW_PROFILE)
                and result.get("desktop_candidate") != "UNVERIFIED")):
        raise ValueError("expected a successful guarded capture")
    names = evidence_names(profile)
    hashes = result.get("artifacts")
    if not isinstance(hashes, dict) or hashes.keys() != set(names):
        raise ValueError("capture artifact list differs from the profile")
    files = {}
    for name in names:
        path = run / name
        if not path.is_file() or path.resolve().parent != run:
            raise ValueError("missing or external artifact: " + name)
        files[name] = path.read_bytes()
        if sha256(files[name]).hexdigest() != hashes[name]:
            raise ValueError("artifact hash mismatch: " + name)
    base = json.loads(files["base-state.json"])
    before = base.get("before") if isinstance(base, dict) else None
    if (not isinstance(before, dict) or before != base.get("after")
            or before.get("sha256") != BASES[profile][1]
            or not isinstance(base.get("backing_file"), str)
            or Path(base["backing_file"]).name != BASES[profile][0]):
        raise ValueError("base verification does not match the capture profile")

    crops = {name: files[name] for name in crop_names(profile)}
    if profile == SWEETLOW_PROFILE:
        # The adopted reading predates the overlay backing field.
        if "overlay_backing_file" in base and base["overlay_backing_file"] != base["backing_file"]:
            raise ValueError("overlay backing evidence differs from the pinned base path")
        verify_sweetlow(files, before)
        return profile, crops

    desktop = require_capture_size(profile, qemuguest.decode_rig_png(files[DESKTOP_FRAME]))
    expected_size = (desktop.w, desktop.h)
    kind = screens.SHELL_MENU_TEMPLATES[profile]
    menu = qemuguest.decode_rig_png(files[kind + ".png"])
    reopened = qemuguest.decode_rig_png(files[MENU_FRAME])
    pixels = screens.menu_pixels(menu)
    baseline = screens.captured_patch(desktop, kind)
    if ((menu.w, menu.h) != screens.SHELL_MENU_BOXES[kind][2:]
            or (reopened.w, reopened.h) != (menu.w, menu.h)
            or not screens.usable_menu(pixels)
            or any(baseline.rgb[i:i + 3] == rgb or reopened.rgb[i:i + 3] != rgb
                   for i, rgb in pixels.items())):
        raise ValueError("menu fingerprint does not distinguish the reopened menu from the desktop")
    if profile == "vista64":
        crop = qemuguest.decode_rig_png(files["desktop-vista64.png"])
        candidate = qemuguest.decode_rig_png(files[VISTA64_CANDIDATE])
        if ((candidate.w, candidate.h) != expected_size or
                (crop.w, crop.h) != expected_size or
                crop.rgb != screens.captured_patch(candidate, "desktop-vista64").rgb):
            raise ValueError("Vista x64 desktop crop differs from the evidence")
        if not vista_menu_closed(candidate, desktop, profile=profile):
            raise ValueError("Vista x64 verification desktop differs in the protected regions")
    return profile, crops


def verify_sweetlow(files, base):
    state = json.loads(files[SWEETLOW_STATE])
    if (not isinstance(state, dict) or state.get("placement") != "remote-tcg"
            or state.get("read_only_base") is not True
            or type(base.get("size_bytes")) is not int or base["size_bytes"] <= 0
            or type(base.get("mtime_ns")) is not int
            or type(state.get("elapsed_ms")) is not int
            or state["elapsed_ms"] < SWEETLOW_SETTLE_SECONDS * 1000
            or not clean_guest(state.get("exit_code"), state.get("shutdown_event"))):
        raise ValueError("SweetLow capture lacks settling, backing or shutdown evidence")
    crop = qemuguest.decode_rig_png(files[screens.SWEETLOW_DESKTOP + ".png"])
    for name in (SWEETLOW_FIRST, DESKTOP_FRAME):
        frame = sweetlow_candidate(qemuguest.decode_rig_png(files[name]))
        if (frame is None or (frame.w, frame.h) != (crop.w, crop.h) or frame.rgb != crop.rgb):
            raise ValueError("SweetLow desktop crop differs from the evidence: " + name)


def adopt(run, templates, index):
    # The capture-only staging bundle needs the evidence schema but does not
    # carry the host's snapshot publication helpers.
    from rigcore.snapbase import SnapshotError, _file_lock, _publish_bytes

    profile, crops = verified_evidence(run.resolve(strict=True))
    try:
        with _file_lock(index.with_suffix(".lock"), 10):
            updates, payload = plan_publication(profile, crops, templates, index)
            templates.mkdir(parents=True, exist_ok=True)
            for target, data in updates.items():
                _publish_bytes(target, data)
            _publish_bytes(index, payload)
    except SnapshotError as error:
        raise OSError("timed out waiting for the shell template index lock") from error
    return [templates / name for name in crops]


def plan_publication(profile, crops, templates, index):
    lines = index.read_text(encoding="ascii").splitlines()
    updates = {}
    for name, data in crops.items():
        target = templates / name
        if target.is_symlink():
            raise ValueError("refusing to replace a different template: " + name)
        entry = "Captured " + name + " SHA-256 " + sha256(data).hexdigest()
        prior = [line for line in lines if line.startswith("Captured " + name + " ")]
        if prior and prior != [entry]:
            raise ValueError("template index fingerprint differs: " + name)
        if not prior:
            lines.append(entry)
        try:
            existing = target.read_bytes()
        except FileNotFoundError:
            existing = None
        if existing != data:
            # A legacy in-place write could leave any prefix, including an empty file.
            if existing is not None and not data.startswith(existing):
                raise ValueError("refusing to replace a different template: " + name)
            updates[target] = data

    def indexed(name):
        target = templates / name
        data = crops.get(name)
        if data is None and target.is_file():
            data = target.read_bytes()
        return data is not None and ("Captured " + name + " SHA-256 "
                                     + sha256(data).hexdigest()) in lines

    if profile == SWEETLOW_PROFILE:
        missing = SWEETLOW_MISSING
    elif profile == "8164":
        missing = WINX_MISSING
    elif all(indexed(name) for guest in ("vista", "vista64") for name in crop_names(guest)):
        missing = VISTA_MISSING
    else:
        missing = None
    if missing in lines:
        lines.remove(missing)

    return updates, ("\r\n".join(lines) + "\r\n").encode("ascii")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--adopt", type=Path, required=True, metavar="RUN_DIR",
                        help="evidence directory confirmed by the maintainer")
    args = parser.parse_args()
    try:
        for path in adopt(args.adopt, Path(screens.TEMPLATE_DIR),
                          Path(__file__).with_name("templates") / "INDEX.txt"):
            print(path)
    except (OSError, ValueError) as error:
        parser.exit(1, "adoption failed: %s\n" % error)


if __name__ == "__main__":
    main()
