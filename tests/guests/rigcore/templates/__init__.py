"""Match repository-owned screen fingerprints from the pinned source."""
from hashlib import sha256
from importlib.util import module_from_spec, spec_from_file_location
from pathlib import Path

from ..pins import repo_bytes


SCREEN_SOURCE = Path(__file__).resolve().parents[2] / "screens.py"
SCREEN_SHA256 = "318f44c6cb47e4812394d1799da67bbfd327880a203aee1dc9ad19057107e8ef"


def _load_screens():
    source = repo_bytes(SCREEN_SOURCE)
    actual = sha256(source).hexdigest()
    if actual != SCREEN_SHA256:
        raise ImportError(f"screen fingerprint source differs from its pin: {SCREEN_SOURCE} SHA-256 {actual}")
    spec = spec_from_file_location("rigcore.templates.screens", SCREEN_SOURCE)
    module = module_from_spec(spec)
    exec(compile(source, str(SCREEN_SOURCE), "exec"), module.__dict__)
    return module


screens = _load_screens()
# relrig-e0 shake2 XP relay, stress-w006, w008 and w010-unconfirmed-fnh.png.
# The active Luna title reads New Connection Wizard. Its background colors
# distinguish it from the inactive caption, even when a wizard is behind it.
screens.WINDOW_TEMPLATES["xp-new-connection"] = (
    ((0, 0), "0055e5005ae7ffffffa8c7f7005ee90161ea0161ea0361ebffffffffffff0361eb0361eb",
     ((0, 0, 150, 13),),
     "1964a8fd656a22076b2b8210c4450674e7c45e309e7c47c23447dc3e19dbca7c"),
)


# Reuse the recorded pixel boxes and hashes from screens.py.
def matches(screen, name):
    return screens.input_match(screen, name)


def run_desktop(screen, guest, *, console=False):
    """Authorize Run opening on a desktop confirmed for this profile."""
    if guest in ("98se", "98se-sl", "me", "xp"):
        return screens.run_desktop_match(screen, screens.desktop_kind(guest), console=console)
    return False


# Only exact modal templates count here.
def modal9x(screen):
    return screens.modal98(screen)
