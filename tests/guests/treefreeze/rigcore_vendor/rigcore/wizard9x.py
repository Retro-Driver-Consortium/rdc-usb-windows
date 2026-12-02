"""One foreground-confirmed 9x wizard action per observation."""
from collections import Counter
from dataclasses import dataclass
import re
import time

from .dialogs import capture_unknown, guarded_key
from .templates import screens


@dataclass(frozen=True)
class Page:
    name: str
    titles: tuple
    phrases: tuple
    key: str | None


HARDWARE = ("Add New Hardware Wizard",)
UPDATE = ("Update Device Driver Wizard",)
WIZARDS = HARDWARE + UPDATE

# Each group requires one of its phrases. Keep action words and negation
# literal, even when OCR differs elsewhere in a phrase.
PAGES = (
    Page("hardware-searching", ("New Hardware Found",), (), None),
    Page("copy-progress", ("Copying Files...",), (("source",), ("destination",)), None),
    Page("copy-files", ("Copying Files...", "Insert Disk", "New Hardware Found"),
         (("copy files from",),), "source"),
    Page("insert-disk", ("Insert Disk",), (("insert the", "insert your"), ("ok", "0k", "tik")), "ret"),
    Page("restart-progress", ("System Settings Change",), (), None),
    Page("restart", ("System Settings Change",), (("restart your computer",), ("yes",), ("no",)), "alt-n"),
    Page("select-disk", ("Install From Disk",),
         (("copy manufacturer s files from", "copy files from"),), "source"),
    Page("select-driver", WIZARDS + ("Select Device",),
         (("have disk",), ("manufacturer", "model", "select a device", "select the driver")), "alt-h"),
    Page("no-driver-next", WIZARDS, (("unable to locate", "unable to find"), ("click next",)), "ret"),
    Page("finish-no-driver", WIZARDS, (("has not installed a driver",),), "ret"),
    Page("finish-no-software", WIZARDS,
         (("unable to locate", "unable to find", "did not find a driver"), ("finish",)), "ret"),
    Page("finish", WIZARDS,
         (("finished installing", "installation is complete", "installation complete",
           "installation is finished", "installation finished"),), "ret"),
    Page("updated-driver", WIZARDS,
         (("found an updated driver", "updated driver found", "the updated driver"),), "ret"),
    Page("wizard-progress", WIZARDS, (("windows driver file search",),), None),
    Page("install-error", WIZARDS, (("encountered an error",), ("error code",)), None),
    Page("driver-ready", WIZARDS,
         (("ready to install", "location of driver", "windows has found a driver"),), "ret"),
    Page("search-locations", WIZARDS,
         (("search for",), ("specify a location", "cd rom drive", "click next to start the search")), "ret"),
    Page("search-choice", WIZARDS,
         (("search for the best driver", "a better driver than the one your device is using now"),
          ("display a list", "list of all the drivers")), "alt-s"),
    Page("me-search-choice", WIZARDS,
         (("automatic search for a better driver",), ("specify the location",)), "alt-s"),
    Page("welcome", WIZARDS,
         (("searches for new drivers for", "searches for updated drivers for",
           "this wizard searches", "wizard searches for"),), "ret"),
)
PAGES_BY_NAME = {page.name: page for page in PAGES}
LITERAL = frozenset("click next finish finished restart installed unable not yes no ok have".split())
WAIT_PAGE = {"wizard-progress": "driver-ready", "restart-progress": "restart",
             "hardware-searching": "copy-files", "copy-progress": "copy-files"}


def tokens(text):
    return re.findall("[a-z0-9]+", text.casefold())


def near(actual, expected):
    if actual == expected:
        return True
    if len(expected) < 4 or expected in LITERAL or abs(len(actual) - len(expected)) > 1:
        return False
    if len(actual) == len(expected):
        return sum(a != b for a, b in zip(actual, expected)) == 1
    short, long = sorted((actual, expected), key=len)
    at = next((i for i, (a, b) in enumerate(zip(short, long)) if a != b), len(short))
    return short[at:] == long[at + 1:]


def phrase_starts(words, expected):
    return (i for i in range(len(words) - len(expected) + 1)
            if all(near(a, b) for a, b in zip(words[i:i + len(expected)], expected)))


def has_phrase(words, phrase):
    return next(phrase_starts(words, tokens(phrase)), None) is not None


def text_pages(window):
    words = tokens(window.text or "")
    matched = [page for page in PAGES if window.title in page.titles and
               all(any(has_phrase(words, phrase) for phrase in group) for group in page.phrases)]
    # A search heading can persist beneath a modal and during repaint.
    fallback = {"wizard-progress": "driver-ready", "hardware-searching": "copy-files",
                "restart-progress": "restart"}
    names = {page.name for page in matched}
    return [page for page in matched if fallback.get(page.name) not in names]


# (body width, body height, page, relative sample boxes, SHA-256).
# The source is the archived Windows 98 SE and ME wizard replay.
FRAME_RULES = (
    (435, 300, "welcome", ((149, 12, 218, 16), (148, 91, 145, 13)),
     "27bddab6a35c629de14f39b7b1133dac8d85eecb5a33c28641d37d50ad76d8a5"),
    (435, 300, "search-choice", ((148, 12, 185, 15), (167, 95, 149, 13)),
     "eec640a10260073e429cd619e682923cb10b16a40e070c0ac24170687fbb5290"),
    (435, 300, "search-locations", ((149, 39, 201, 14), (167, 94, 102, 15)),
     "fc7dc1a8d95362a96275b975350306d5f59bb03713010de40a993aff31aaf32b"),
    (435, 300, "updated-driver", ((149, 13, 277, 30), (159, 175, 133, 15)),
     "025475f18b5af957f2af398f4e6132e2ec61dfb8d2a5bd491187afbb1cd434d6"),
    (435, 300, "driver-ready", ((148, 12, 217, 15), (149, 90, 145, 14)),
     "1bd3de77cbeb583a23af32b12595f3a8cf6fc3beb810fb610bfb918463db9794"),
    (435, 300, "finish", ((149, 80, 160, 14), (149, 93, 145, 15)),
     "0dc4a1264073bb2efef0595f990e212dfdfb35f2172bde32d8463b452f82e036"),
    (435, 300, "finish", ((149, 80, 160, 14), (310, 80, 113, 14)),
     "b575a77fda85bcde174e1c7eea4c0b00b813cfb61784884ebec611ed24f608be"),
    (435, 300, "no-driver-next", ((149, 13, 267, 15), (150, 39, 259, 15)),
     "2430938374cb261d6003f2e677f8c35c5977947f55164b1e9f2ab83853765f9d"),
    (435, 300, "finish-no-driver", ((193, 15, 94, 14), (149, 80, 250, 15)),
     "f7c9122fe07689202d1061e99d0ab5535007ececafe66d464bd883e5d3b4be37"),
    (435, 300, "finish-no-software", ((148, 13, 243, 28), (149, 52, 269, 15)),
     "89c7b8be7fb1f2e68c62e8c7190326b11b4592d750d93201dc4b5db9312554e5"),
    (435, 300, "me-search-choice", ((148, 13, 241, 15), (149, 133, 145, 15)),
     "a06b5122cbba83c7d13a111b0678a65bdde1bb803910c3bbbfd2d500ae69674c"),
    (435, 300, "wizard-progress", ((148, 12, 217, 15), (268, 266, 76, 23)),
     "eb14aab6b2ddd1472e205f329685196a0c22c3031a4d9e277e846cf8205c89db"),
    (357, 116, "restart", ((59, 52, 110, 15), (185, 82, 74, 23)),
     "f38ca179391d3e0bf846c0c89fc54f09a553dccea48894dda86cfa8922440b16"),
    (435, 300, "install-error", ((149, 80, 277, 28), (149, 118, 48, 14)),
     "93fbceb8f28b6f64fddc4e1959fcf83baa9575158b4a56f92f8ba7c52ea0fbf0"),
)

FRAME_LAYOUTS = {(title, width, height) for width, height, name, _, _ in FRAME_RULES
                 for title in PAGES_BY_NAME[name].titles}


def frame_pages(window):
    body = window.body
    if (window.position is None or body is None
            or (window.title, body.w, body.h) not in FRAME_LAYOUTS):
        return set()
    band = screens.titlebar(window.screen)
    left, top = window.position
    if band != (top, left, left + body.w - 1):
        return set()
    found = {PAGES_BY_NAME[name] for width, height, name, boxes, digest in FRAME_RULES
            if window.title in PAGES_BY_NAME[name].titles and (body.w, body.h) == (width, height)
            and screens.patch_matches(window.screen, left, top + 18, boxes, digest)}
    # A disabled Next can coexist with all the ready-page copy already painted.
    progress = PAGES_BY_NAME["wizard-progress"]
    ready = PAGES_BY_NAME["driver-ready"]
    return {progress} if found == {progress, ready} else found


def restart_yes_focused(window):
    # The 98 SE controller prompt shows a dotted focus rectangle inside Yes.
    body = window.body
    return (PAGES_BY_NAME["restart"] in frame_pages(window)
            and screens.patch_matches(body, 0, 0, ((101, 81, 75, 23), (182, 81, 75, 23)),
                                      "7fef2d3640d4ee3f70898e1515ab5b0532bb0f79a52d044fb96aceba4635b9e2"))


def match(window):
    if window.body is None:
        return None
    textual = set(text_pages(window))
    visual = frame_pages(window)
    # The same file-search heading also occurs on a fully painted page.
    progress = PAGES_BY_NAME["wizard-progress"]
    ready = PAGES_BY_NAME["driver-ready"]
    if visual == {progress} and textual <= {ready, progress}:
        return progress
    if (textual == {progress} and visual == {ready}
            or textual == {PAGES_BY_NAME["restart-progress"]} and visual == {PAGES_BY_NAME["restart"]}):
        textual.clear()
    if textual and visual and textual != visual:
        return None
    candidates = textual or visual
    return next(iter(candidates)) if len(candidates) == 1 else None


# Control slots relative to the classic wizard body. Its title and both
# frame edges come from the same screenshot in foreground9x.
RADIOS = {
    "search-choice": (151, 46, 94),
    "me-search-choice": (151, 161, 190),
    "updated-driver": (144, 113, 174),
}


def classic_body(window):
    body = window.body
    return body is not None and (body.w, body.h) == (435, 300)


def radio_choice(window, name):
    """Return the manual or updated selection, or None for an unreadable pair."""
    if not classic_body(window):
        return None
    x, first, second = RADIOS[name]
    white, black = (255, 255, 255), (0, 0, 0)
    ring = ((3, 0, (135, 136, 143)), (4, 1, black), (0, 5, black),
            (9, 5, (192, 199, 200)), (10, 5, white), (3, 11, white))
    filled = (white, black, black, white) + (black,) * 8 + (white, black, black, white)
    marks = []
    for top in (first, second):
        body = window.body
        if not all(body.px(x + dx, top + dy) == color for dx, dy, color in ring):
            return None
        center = tuple(body.px(x + dx, top + dy) for dy in range(4, 8) for dx in range(3, 7))
        if center not in ((white,) * 16, filled):
            return None
        marks.append(center == filled)
    if marks[0] == marks[1]:
        return None
    return marks[0] if name == "updated-driver" else marks[1]


UNCHECKED = "ed41d868cdaf0dd462f3943ba449fdb38821de73b9d4f983a3872d08853849d9"
DISABLED_UNCHECKED = "b7d550a7d317ddb4be532ae3091e8270764cedcdd190adfa5851bc6e05f9e558"


def default_search(window):
    return classic_body(window) and all(
        screens.patch_matches(window.body, 149, y, ((0, 0, 13, 13),), digest)
        for y, digest in ((62, UNCHECKED), (94, UNCHECKED),
                          (127, DISABLED_UNCHECKED), (159, UNCHECKED)))


NEXT = (
    # Black Next labels on search pages and the welcome/ready pages.
    "b29396ba6dda148167897614ae704075c7dca60b764cb60809d8e138ce743a35",
    "aa9b7683778fb1a62d159e224b2080db13acd8720ca2ebec4c90cb6d01cbfa12",
    # Gray Next in the archived driver-ready page. Keep its exact
    # border distinct from the gray search-progress button.
    "0465e1591b69434929b12d4881a940cbcabdf36b763ad25877da8f7eb36aa5bf",
)
FINISH = "9b65a78de5e7ee0ce20f405a61bebf263fce998b3623b7cefe0d00f92c956bcb"


def navigation_ready(window, name):
    expected = (FINISH,) if name.startswith("finish") else NEXT
    return any(screens.patch_matches(window.body, 0, 0, ((267, 266, 75, 23),), digest)
               for digest in expected)

FINISH_TEXT = "7055a8b60eafe295453250d08717a3870f5385158b0502fa24fe84e2caaf40e9"


def covered_finish(window, owner_frame):
    if owner_frame is None or owner_frame[0] not in WIZARDS or owner_frame[1] is None:
        return False
    x, y = owner_frame[1]
    # Match the inactive wizard caption and the completion line above
    # the modal. The archived install-error panel shares the caption.
    return (screens.patch_matches(window.screen, x, y, ((2, 2, 158, 14),),
                                  "47f49a4cd9d26052ed20a18b256823aea7f1bed0acbea5e47ecbe6d7265501e5")
            and screens.patch_matches(window.screen, x, y + 18, ((149, 80, 160, 14),),
                                      FINISH_TEXT))


def cancel_enabled(window):
    return classic_body(window) and screens.patch_matches(
        window.body, 0, 0, ((352, 266, 75, 23),),
        "fd414efde26ca17879aa35046bc68d53fe5cedf1e011b9e59c340f5afa806708")


# Subject text comes from the heading in the archived welcome pages.
# Discard explanatory prose before testing the literal device name.
SUBJECT = {
    "welcome": (("searches for new drivers for", "searches for updated drivers for", "searches for"),
                r"\ba device driver\b|\bback\b\s+cancel\s*$"),
    "me-search-choice": (("found the following new hardware",),
                         r"\bwindows can automatically search\b|\bwhat would you like to do\b"),
}


@dataclass(frozen=True)
class Step:
    status: str
    page: str | None = None
    key: str | None = None
    evidence: tuple = ()
    restart_pending: bool = False


class Wizard:
    """Track one wizard from its observed device heading."""

    def __init__(self, *, subject, manual=False, directory, media_prompt=None, evidence_ocr=None,
                 wait_timeout=60, clock=time.monotonic, wait_after_driver_ready=False,
                 recognize=match):
        if not subject.strip() or wait_timeout <= 0:
            raise ValueError("a device subject and positive progress timeout are required")
        self.subject = " ".join(subject.split()).casefold()
        self.manual = manual
        self.directory = directory
        self.evidence_ocr = evidence_ocr
        self.media_prompt = re.compile(media_prompt, re.I) if media_prompt else None
        self.clock = clock
        self.wait_timeout = wait_timeout
        self.recognize = recognize
        self.wait_since = None
        self.wait_after_driver_ready = wait_after_driver_ready
        self.driver_ready_action = None
        self.owned = False
        self.owner_frame = None
        self.foreign = False
        self.previous_page = None
        self.sent = set()
        self.actions = Counter()
        self.configured = None
        self.finished = False
        self.restart_pending = False
        self.answered_restart = None

    def failure(self, status, window, name=None):
        evidence = capture_unknown(window, self.directory, ocr=self.evidence_ocr)
        return Step(status, name, evidence=tuple(evidence), restart_pending=self.restart_pending)

    def owns_subject(self, name, text):
        """Return None when the device heading cannot be read."""
        starts, end = SUBJECT[name]
        body = " ".join((text or "").split())
        spans = list(re.finditer("[a-z0-9]+", body, re.I | re.ASCII))
        words = [span[0].casefold() for span in spans]
        for phrase in starts:
            expected = tokens(phrase)
            at = next(phrase_starts(words, expected), None)
            if at is not None:
                heading = body[spans[at + len(expected) - 1].end():].lstrip(" :")
                parts = re.split(end, heading, maxsplit=1, flags=re.I)
                subject = parts[0].strip().casefold()
                if not subject:
                    return None
                if subject == self.subject:
                    return True
                if len(parts) == 1 and self.subject.startswith(subject):
                    return None
                return False
        return None

    def miss_observation(self):
        # Until the wizard reappears, the old position cannot authorize
        # keys in a different foreground window.
        self.owned = False

    def step(self, window, refresh, press, *, set_source=None, updated_selected=None,
             manual_selected=None, configure_search=None, restart_now=False):
        """manual_selected is the observed list or specify-location radio state."""
        page = self.recognize(window)
        if page is None:
            self.miss_observation()
            return self.failure("UNKNOWN", window)
        name = page.name
        frame = window.title, window.position
        if name in SUBJECT:
            owned = self.owns_subject(name, window.text)
            if owned is None:
                self.miss_observation()
                return self.failure("UNKNOWN", window, name)
            self.owned = owned
            self.owner_frame = frame if owned else None
            self.foreign = not self.owned
            self.finished = False
        elif window.title in WIZARDS:
            self.foreign = (self.owner_frame != frame
                            or (window.position is None and not (self.owned or self.finished)))
            if self.foreign:
                self.owner_frame = None
                self.finished = False
            self.owned = not self.foreign and not self.finished
        if name == "install-error":
            return self.failure("INSTALL-ERROR" if self.owned else "FOREIGN", window, name)
        wait_page = WAIT_PAGE.get(name, name)
        if wait_page != self.previous_page:
            self.wait_since = None
            self.previous_page = wait_page
        if wait_page != "restart":
            self.answered_restart = None
        if name != "search-locations":
            self.configured = None
        delay_driver_ready = self.wait_after_driver_ready and name == "driver-ready"
        if wait_page == "driver-ready" and self.driver_ready_action is not None:
            title, position, deadline = self.driver_ready_action
            if self.owned and (title, position) == frame:
                if self.clock() >= deadline:
                    return self.failure("STUCK", window, name)
                return Step("WAIT", name, restart_pending=self.restart_pending)
        closing = ((name.startswith("finish") and self.finished)
                   or (wait_page == "restart" and frame == self.answered_restart))
        unpainted = (page.key is not None and window.title in WIZARDS and classic_body(window)
                     and name != "select-driver" and not navigation_ready(window, name))
        if restart_now and name == "restart" and not closing:
            unpainted = not restart_yes_focused(window)
        if ((page.key is None or unpainted) and not self.foreign) or closing:
            now = self.clock()
            if self.wait_since is None:
                self.wait_since = now
            if now - self.wait_since >= self.wait_timeout:
                return self.failure("STUCK", window, name)
            return Step("WAIT", name, restart_pending=self.restart_pending)
        if name == "restart":
            if not (self.finished or self.owned and covered_finish(window, self.owner_frame)):
                return self.failure("FOREIGN", window, name)
        elif not self.owned:
            return self.failure("FOREIGN", window, name)
        if name == "insert-disk" and (self.media_prompt is None
                                      or not (self.media_prompt.search(window.text or "")
                                              or self.media_prompt.search(" ".join((window.text or "").split())))):
            return self.failure("UNKNOWN", window, name)

        configured = name == "search-locations" and self.configured == window.identity
        if (name == "search-locations" and not configured and configure_search is None
                or name == "updated-driver" and type(updated_selected) is not bool
                or name in ("search-choice", "me-search-choice") and type(manual_selected) is not bool):
            return self.failure("UNKNOWN", window, name)

        key = page.key
        if name == "restart" and restart_now:
            key = "ret"
        if name == "updated-driver":
            # Windows rdcu-9x/README.md:32 records Alt+T. Enter requires
            # the caller's fresh observation of the updated-driver radio.
            key = "ret" if updated_selected else "alt-t"
        if name in ("search-choice", "me-search-choice"):
            # Windows byhand9x/run_byhand9x.py:72-73 records these accelerators.
            if manual_selected == self.manual:
                key = "ret"
            elif name == "search-choice":
                key = "alt-d" if self.manual else "alt-s"
            elif self.manual:
                key = "alt-s"
            else:
                return self.failure("UNKNOWN", window, name)
        if name == "search-locations" and not configured:
            key = "configure-search"
        action = name, window.identity, key
        if self.actions[name] >= 48 or (action in self.sent and not delay_driver_ready):
            return self.failure("STUCK", window, name)

        if key == "configure-search":
            acted = refresh().identity == window.identity and configure_search(window, refresh)
            if acted:
                observed = refresh()
                acted = (observed.title == window.title and observed.position == window.position
                         and observed.body is not None and self.recognize(observed) == page)
                if acted:
                    self.configured = observed.identity
        elif key == "source":
            if set_source is None:
                return self.failure("UNKNOWN", window, name)
            acted = refresh().identity == window.identity and set_source(window, refresh)
        else:
            acted = guarded_key(window, refresh, press, key)
        if not acted:
            return Step("CHANGED", name, restart_pending=self.restart_pending)
        self.actions[name] += 1
        self.sent.add(action)
        self.wait_since = None
        if delay_driver_ready:
            # The cursor and text can repaint before Windows advances.
            self.driver_ready_action = (window.title, window.position, self.clock() + self.wait_timeout)
        elif name in SUBJECT:
            self.driver_ready_action = None
        if name == "restart":
            self.finished = False
            self.answered_restart = frame
            self.restart_pending = key == "ret"
            self.wait_since = self.clock()
        if name.startswith("finish"):
            self.finished = name == "finish"
            self.owned = False
            if not self.finished:
                self.owner_frame = None
            return Step("FINISHED" if name == "finish" else "NO-DRIVER", name, key,
                        restart_pending=self.restart_pending)
        return Step("ADVANCED", name, key, restart_pending=self.restart_pending)
