"""Replay a hash-pinned archive inventory without starting a guest.

The JSON inventory holds one record per archived frame: path relative to root,
SHA-256, observed title, OCR text, expected page and off-line action. A modal
may also name the preceding wizard's position and configured media prompt.
"""
import argparse
from collections import Counter
from dataclasses import replace
from hashlib import sha256
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parent))
import leg_shake as leg

wizard = leg.wizard9x
dialogs = leg.dialogs


def replay_frame(root, case, temp):
    path = root / case["path"]
    if sha256(path.read_bytes()).hexdigest() != case["sha256"]:
        raise ValueError(f"archive digest mismatch: {path}")
    screen = leg.q.read_rig_png(path)
    if case.get("desktop"):
        if not leg.shake_98_desktop(screen):
            raise ValueError(f"archived idle desk rejected: {path}")
        for x, y, width, height in ((2, 440, 55, 20), (7, 120, 90, 100),
                                    (150, 192, 160, 82), (155, 459, 90, 16)):
            pixels = bytearray(screen.rgb)
            for row in range(y, y + height):
                start = (row * screen.w + x) * 3
                pixels[start:start + width * 3] = bytes((135, 136, 143)) * width
            if leg.shake_98_desktop(leg.q.Screen(screen.w, screen.h, bytes(pixels))):
                raise ValueError(f"covered desk accepted: {path} at {(x, y)}")
        return "desktop", "no key"

    observation = leg.dialogs.observe(lambda: screen, lambda f: dialogs.foreground9x(f, None),
                                      lambda _: case["text"])
    if observation.title != case["title"]:
        raise ValueError(f"{path}: unexpected foreground {observation.title!r}")
    page = wizard.match(observation)
    name = page.name if page else None
    if name != case["page"]:
        raise ValueError(f"{path}: expected {case['page']}, got {name}")
    if case.get("visual"):
        without_ocr = wizard.match(replace(observation, text=""))
        if without_ocr is None or without_ocr.name != name:
            raise ValueError(f"{path}: full-frame recognition failed")
    if page is None:
        if case.get("keys") or case.get("status") is not None:
            raise ValueError(f"{path}: an unknown frame cannot authorize input")
        return None, "no key"

    subject = case.get("subject") or "Replay device"
    walker = wizard.Wizard(subject=subject, directory=temp, media_prompt=case.get("media_prompt"))
    keys = []
    # Some archives begin midway through discovery. Supply only the prior
    # owned heading in those cases, keeping the tested frame and refresh real.
    if name not in wizard.SUBJECT:
        position = case.get("owner_position", observation.position)
        title = wizard.HARDWARE[0]
        welcome = dialogs.Window(screen, title, leg.q.Screen(1, 1, b"\0\0\0"),
                                 f"This wizard searches for {subject}",
                                 tuple(position) if position is not None else None)
        walker.step(welcome, lambda: welcome, keys.append)
        keys.clear()

    options = {}
    if name in wizard.RADIOS:
        mark = wizard.radio_choice(observation, name)
        options["updated_selected" if name == "updated-driver" else "manual_selected"] = mark
    if name == "search-locations":
        options["configure_search"] = lambda current, _: wizard.default_search(current)
    sources = []
    if case.get("source"):
        def set_source(current, refresh):
            sources.append(current.identity)
            return current.identity == refresh().identity
        options["set_source"] = set_source

    step = walker.step(observation, lambda: observation, keys.append, **options)
    if step.key == "configure-search":
        step = walker.step(observation, lambda: observation, keys.append, **options)
    if keys != case.get("keys", []) or step.status != case["status"] or bool(sources) != bool(case.get("source")):
        raise ValueError(f"{path}: expected {case['status']} {case.get('keys', [])}, got {step.status} {keys}")
    if name == "install-error":
        left, top = observation.position
        displaced = replace(observation, position=(left + 1, top))
        step = walker.step(displaced, lambda: displaced, keys.append)
        if step.status != "FOREIGN" or keys:
            raise ValueError(f"{path}: displaced install-error frame claimed ownership")
        return name, "INSTALL-ERROR"
    return name, step.status


def replay_transcripts(path):
    title = wizard.HARDWARE[0]
    frame = leg.q.Screen(1, 1, b"\0\0\0")
    expected = (
        "welcome search-choice search-locations no-driver-next finish-no-driver "
        "welcome search-choice search-locations driver-ready finish "
        "welcome search-choice search-locations no-driver-next finish-no-driver "
        "welcome search-choice search-locations driver-ready finish "
        "welcome search-choice search-locations driver-ready finish "
        "welcome search-choice search-locations no-driver-next finish-no-driver "
        "me-search-choice wizard-progress wizard-progress none me-search-choice finish-no-software"
    ).split()
    lines = path.read_text(encoding="utf-8-sig").splitlines()
    if len(lines) != len(expected):
        raise ValueError(f"{path}: unexpected transcript count")
    for line, target in zip(lines, expected):
        _, copy = line.split(": ", 1)
        caption = title if copy.startswith(title) else ""
        page = wizard.match(dialogs.Window(frame, caption, frame, copy))
        if (page.name if page else "none") != target:
            raise ValueError(f"{path}: {line} expected {target}, got {page}")
    return len(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("inventory", type=Path)
    parser.add_argument("--transcripts", type=Path)
    args = parser.parse_args()
    cases = json.loads(args.inventory.read_text(encoding="ascii"))
    outcomes = Counter()
    with TemporaryDirectory() as temp:
        for case in cases:
            outcome = replay_frame(args.root, case, temp)
            outcomes[outcome] += 1
    print(f"{len(cases)} archive frames: {dict(sorted(outcomes.items(), key=lambda row: str(row[0])))}")
    if args.transcripts:
        print(f"{replay_transcripts(args.transcripts)} supplied wizard transcripts passed")


if __name__ == "__main__":
    main()
