# 0172. Validate shell capture frames before use

Status: agreed for the directed rig correction.

Require a pinned pre-menu desktop for screenshot capture on every
profile. For both Vista profiles, require the focused empty search
frame and one frame per pinned query in order. Live and screenshot
capture share the desktop and search checks. Query evidence may show
the caret off because it blinks.

Require successive matching menu crops after every live opening. Use
the existing bounded wait and retry only on a verified desktop. Check
a fresh Vista frame for the expected text and a visible caret before
Ctrl+A. Check a fresh frame for the active blue selection over that
text before typing the replacement. Check the empty field in a fresh
frame before typing the first query. Check a fresh matching menu and
the last query, if applicable, before Escape.

Keep the existing exclusion for pixels identical to the pre-menu
desktop. Between menu and query frames, allow differences only in the
editable search field (x 14 through 224, rows 56 through 42 pixels
from the bottom) or the Vista x86 Defender balloon rectangle from
record 0170. The current Vista crops start at x 262, so only the
balloon exclusion intersects a crop. Compare the raw menu frames
even at pixels excluded for matching the desktop. Keep all adopted
PNGs and fingerprints.

Host checks cover supplied desktop and query rejection, input blocked
after focus loss, delayed menu drawing, and pixel differences inside
and outside the permitted regions. No guest reading yet.
