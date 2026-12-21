"""One shared known-dialog catalogue for the guest rigs (roadmap task 11.52).

For each operating system the catalogue lists the screens a rig may meet in an
unattended run: the idle desktop, and each dialog with the action that answers
it. A screen that is neither is an unknown dialog: the leg stops at once with a
screenshot and the verdict "unknown dialog" (`UNKNOWN_VERDICT`), instead of
waiting out its time budget.

The templates are the pinned fingerprints of `screens.py` (through
`rigcore.templates`); the catalogue adds no pixel readings of its own. A
catalogue entry names a template and the action; a rig keeps its own way of
sending the key (the action is a key name, `none` or `stop`).

Use:

    verdict = catalogue.classify(screen, "xp")            # one look
    watch = catalogue.Watch("xp")                        # a leg's loop
    v = watch.look(screen)                               # v.stop is True: stop the leg
    catalogue.stop_leg(v, evidence_dir, write_png)       # screenshot + verdict file

`classify` is for phases where a desktop or a known dialog is expected (after
the logon, not during the boot or Setup's own screens): call it only there.
"""
from dataclasses import dataclass
import json
import os
from pathlib import Path
import time

UNKNOWN_VERDICT = "unknown dialog"
UNKNOWN_EXIT = 87
KNOWN_STOP_EXIT = 86        # a catalogue entry whose action is "stop" (a storage error screen)
VERDICT_FILE = "unknown-dialog.json"

# Profile -> catalogue group. Profiles are the names in placement.json.
GROUPS = {
    "95": "9x", "98": "9x", "98fe": "9x", "98se": "9x", "98se-sl": "9x", "me": "9x",
    "nt31": "ntold", "nt35": "ntold", "nt351": "ntold", "nt4": "ntold", "nt40": "ntold",
    "2000": "2000",
    "xp": "xp", "xp64": "xp", "2003x64": "xp",
    "vista": "nt6", "vista64": "nt6",
    "7": "nt6", "764": "nt6", "8": "nt6", "864": "nt6", "81": "nt6", "8164": "nt6", "8164pc": "nt6",
    "10": "nt6", "1064": "nt6", "10pc": "nt6", "1064pc": "nt6",
}

# Desktop (idle) templates per profile: FIXED_TEMPLATES / captured desktops of screens.py.
DESKTOPS = {
    "98se": ("desktop-98se", "desktop-98se-poller"), "98se-sl": ("desktop-98se-sl",), "me": ("desktop-me",),
    "2000": ("desktop-2000", "desktop-2000-800"),
    "xp": ("desktop-xp", "desktop-xp-x98a", "desktop-xp-x98b"), "xp64": ("desktop-xp64", "desktop-xp64-bare"),
    "vista": ("desktop-vista",), "vista64": ("desktop-vista64",),
    "7": ("desktop-7", "desktop-7-x98"), "764": ("desktop-764",), "81": ("desktop-81",), "8164": ("desktop-81",),
    "10": ("desktop-10",), "1064": ("desktop-10",), "1064pc": ("desktop-1064pc",),
}


@dataclass(frozen=True)
class Entry:
    name: str            # the dialog's name in the catalogue
    template: str        # screens.WINDOW_TEMPLATES / FIXED_TEMPLATES name
    action: str          # key name (as the rigs send it), "click-default", "path", "none" or "stop";
                         # "a,b" is a sequence: send a, look again (the dialog must still be the same), send b
    note: str = ""


# Per group: dialogs that are expected and answered (or, action "stop", that end the leg with their own
# verdict, as a storage error screen does: that is the product's finding, not an unknown dialog).
ENTRIES = {
    "9x": (
        Entry("add-hardware-wizard", "9x-wizard", "ret", "Add New Hardware wizard page; the wizard logic decides the key"),
        Entry("copy-files", "9x-copy", "path", "Copy files from: edit field, type the source path"),
        Entry("insert-disk", "9x-insert", "ret"),
        Entry("insert-disk-copy", "9x-insert-copy", "path"),
        Entry("unsafe-removal", "9x-unsafe-removal", "ret", "Windows Me: Unsafe Removal of Device, OK"),
        Entry("disk-write-error", "disk-write-error", "stop", "system modal storage error; a finding, not a rig fault"),
        Entry("disk-read-error", "disk-read-error", "stop", "system modal storage error; a finding, not a rig fault"),
    ),
    "2000": (
        Entry("driver-signing", "sig2k", "ret", "Digital Signature Not Found / Driver Signing"),
        Entry("found-new-hardware", "w2k-fnh-page", "ret"),
        Entry("unsafe-removal", "unsafe-removal", "ret"),
        Entry("run", "run", "none", "the Run box the rig opened itself"),
    ),
    "xp": (
        Entry("xp-logo", "xp-logo", "alt-c", "Windows Logo testing: Continue Anyway"),
        Entry("driver-signing", "sig2k", "ret"),
        Entry("unsafe-removal", "unsafe-removal", "ret"),
        Entry("fnh-no-driver", "xp-fnh-no-driver", "esc"),
        Entry("fnh-internet", "xp-fnh-internet", "alt-t,ret", "No, not this time; look again, then Next"),
        Entry("fnh-next", "xp-fnh-next", "ret"),
        Entry("fnh-finish", "xp-fnh-finish", "ret"),
        Entry("fnh-page", "xp-fnh", "esc"),
        Entry("new-connection", "xp-new-connection", "esc"),
        Entry("run", "run", "none"),
    ),
    "nt6": (
        Entry("unsigned-driver", "unsigned", "click-default", "Install this driver software anyway"),
        Entry("consent", "consent-vista", "click-default"),
        Entry("consent-7", "consent-7", "click-default"),
        Entry("consent-8", "consent-winx", "click-default"),
        Entry("consent-10", "consent-10", "click-default"),
        Entry("unsafe-removal", "unsafe-removal", "ret"),
    ),
}


def group_of(guest):
    try:
        return GROUPS[guest]
    except KeyError:
        raise ValueError("unknown guest profile %r (known: %s)" % (guest, ", ".join(sorted(GROUPS)))) from None


@dataclass(frozen=True)
class Verdict:
    state: str                    # "idle", "known", "boot" (a boot or power-off screen), "unknown" or "blank"
    name: str = ""                # the entry's or the desktop's name
    action: str = ""              # the entry's action ("" unless known)
    digest: str = ""              # SHA-256 of the screen's pixels
    stop: bool = False            # True: stop the leg now (unknown dialog, or a "stop" entry)
    reason: str = ""

    @property
    def verdict(self):
        return UNKNOWN_VERDICT if self.state == "unknown" else self.name


def _screens():
    from .templates import screens
    return screens


def dialog_present(screen):
    """True when a window title bar over a grey or white face is on the screen (the Luna and classic
    title colours; screens.titlebar and face_share). Aero (Vista and later) windows are not found by it."""
    s = _screens()
    t = s.titlebar(screen)
    if t is None:
        return False
    y, x0, x1 = t
    return y <= screen.h - 60 and s.face_share(screen, y, x0, x1) >= s.FACE_SHARE_MIN


def _blank(screen):
    rgb = screen.rgb
    return len(rgb) == 0 or not any(rgb[::997])


def mostly_dark(screen, share=0.85):
    """A boot, logo or power-off screen: nearly all black pixels (sampled), no window."""
    rgb, n, dark = screen.rgb, 0, 0
    for i in range(0, len(rgb) - 2, 3 * 37):
        n += 1
        if rgb[i] < 24 and rgb[i + 1] < 24 and rgb[i + 2] < 24:
            dark += 1
    return n > 0 and dark >= n * share


def classify(screen, guest):
    """One look at a screen of this guest profile. Needs a settled screen (the caller keeps its own cadence)."""
    group = group_of(guest)
    s = _screens()
    digest = screen.digest() if screen is not None else ""
    if screen is None or _blank(screen):
        return Verdict("blank", "blank", digest=digest, reason="no screen or an all-black one")
    if group in ("xp", "2000"):
        if s.xp_boot(screen):
            return Verdict("boot", "xp-boot", digest=digest)
        if s.poweroff_screen(screen):
            return Verdict("boot", "xp-poweroff", digest=digest)
    for kind in DESKTOPS.get(guest, ()):
        try:
            if s.input_match(screen, kind):
                return Verdict("idle", kind, digest=digest)
        except (KeyError, ValueError, OSError):
            continue
    for e in ENTRIES.get(group, ()):
        try:
            if s.input_match(screen, e.template):
                return Verdict("known", e.name, e.action, digest, stop=e.action == "stop")
        except (KeyError, ValueError, OSError):
            continue
    if group == "9x":
        fault = s.fatal_exception98(screen)
        if fault is not None:
            code, address = fault
            return Verdict("known", "fatal-exception", "stop", digest, stop=True,
                           reason="FATAL-EXCEPTION %s at %s" % (code, address))
        # The rigs' own reading of 98 SE and ME dialogs: a title bar over a grey face, told apart by its width
        # and a white edit field (screens.dialog98), and the system's blue text-mode message.
        kind = s.dialog98(screen, recognize_restart=True, recognize_insert_disk=True)
        named = {"wizard": ("add-hardware-wizard", "ret"), "copy-files": ("copy-files", "path"),
                 "box": ("message-box", "ret"), "restart": ("restart", "ret"),
                 "insert-disk": ("insert-disk", "ret"), "insert-disk-copy": ("insert-disk-copy", "path")}
        if kind in named:
            return Verdict("known", named[kind][0], named[kind][1], digest)
        if s.blue_message(screen):
            return Verdict("known", "blue-message", "esc", digest, reason="the system's own text-mode message")
    if group == "9x" and s.modal98(screen) == "restart":
        return Verdict("known", "restart", "ret", digest, reason="the restart question")
    if mostly_dark(screen):
        return Verdict("boot", "dark-screen", digest=digest, reason="almost all black: a boot, logo or power-off screen")
    return Verdict("unknown", "", "", digest, reason="matches no catalogue entry for %s" % guest)


class Watch:
    """A leg's loop over looks. A look is 'unknown' (and stops the leg) when no entry matches and a dialog (a
    title bar over a grey or white face) is on two looks in a row with the same pixels. A screen that changes
    between looks is the guest still painting, not a dialog; the count restarts. A desktop with an extra tray
    icon or balloon is no dialog and never stops a leg here (the stuck watcher covers a screen that stays).
    `confirm` N > 0 adds a stop for the same unknown screen on N looks in a row, dialog or not; off by
    default, because the catalogue knows desktops only by their exact fixed templates."""

    def __init__(self, guest, confirm=0):
        self.guest, self.confirm = guest, confirm
        group_of(guest)
        self._digest, self._same = None, 0

    def look(self, screen):
        v = classify(screen, self.guest)
        if v.state != "unknown":
            self._digest, self._same = None, 0
            return v
        self._same = self._same + 1 if v.digest == self._digest else 1
        self._digest = v.digest
        if dialog_present(screen) and self._same >= 2:
            return Verdict("unknown", "", "", v.digest, stop=True, reason="a dialog the catalogue does not know")
        if self.confirm and self._same >= self.confirm:
            return Verdict("unknown", "", "", v.digest, stop=True,
                           reason="the same unknown screen for %d looks" % self._same)
        return v


def stop_leg(verdict, evidence_dir, write_png, screen, guest, leg="", extra=None):
    """Write the screenshot and the verdict file for a stop. write_png(path, screen), e.g. qemuguest.write_png.
    Returns the verdict file's path. The leg exits with UNKNOWN_EXIT for an unknown dialog and with
    KNOWN_STOP_EXIT for an entry that ends the leg with its own verdict."""
    d = Path(evidence_dir)
    d.mkdir(parents=True, exist_ok=True)
    png = d / ("unknown-dialog-%s.png" % verdict.digest[:12])
    write_png(str(png), screen)
    rec = {"verdict": verdict.verdict, "guest": guest, "leg": leg, "screen_sha256": verdict.digest,
           "screenshot": png.name, "reason": verdict.reason, "exit": UNKNOWN_EXIT if verdict.state == "unknown" else KNOWN_STOP_EXIT}
    if extra:
        rec.update(extra)
    out = d / VERDICT_FILE
    out.write_text(json.dumps(rec, indent=1, sort_keys=True) + "\n", encoding="ascii")
    corpus = os.environ.get("RDC_RIG_CORPUS_INBOX")
    if corpus:       # keep every failing screen (task 11.53): the inbox is read by corpus.py list-inbox
        inbox = Path(corpus)
        inbox.mkdir(parents=True, exist_ok=True)
        try:
            write_png(str(inbox / ("%s-%s-%s.png" % (guest, time.strftime("%H%M%S"), verdict.digest[:12]))), screen)
        except OSError:
            pass
    return out
