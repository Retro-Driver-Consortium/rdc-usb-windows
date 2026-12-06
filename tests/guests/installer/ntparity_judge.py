"""Shared judging helpers of the NT 4.0 parity rigs (task 19.1-R): inst_ntset.py and inst_ntfilt.py.

Text in, facts out; no file access. They are replayed offline by test_nt_judges_mutation.py.
"""
import re

BS = chr(92)
NL = chr(10)

# every host line about node 0 whose rest is a lifecycle state change, classified by its label (a stop that failed is its own
# label, so that "stop failed -> 0" is never read as a stop; a start device may be qualified: "function rdcuxhci start device")
_NODE0 = re.compile(r"^host: node 0 ([^\n]*)$", re.M)
_STATE = re.compile(r"(query stop|stop failed|stop|cancel stop|query remove|remove failed|remove|cancel remove|surprise removal|"
                    r"shutdown|(?:(?:function|lower filter|upper filter) )?(?:\S+ )?start device)(?![A-Za-z])")
_BLOCK = re.compile(r"^fastpoll[.]mode=([0-9A-Fa-f]{8})\nfastpoll[.]opened=([0-9A-Fa-f]{8})\nfastpoll[.]fallbacks=([0-9A-Fa-f]{8})$", re.M)
_BLOCKLINE = re.compile(r"^fastpoll[.](?:mode|opened|fallbacks)=", re.M)


class _Life(object):
    """One node 0 lifecycle line: its label, its text (group(0)) and its span."""

    def __init__(self, m, label):
        self.label = label
        self._m = m

    def group(self, n=0):
        return self.label if n == 1 else self._m.group(0)

    def start(self):
        return self._m.start()

    def end(self):
        return self._m.end()


def _life(d):
    out = []
    for m in _NODE0.finditer(d):
        s = _STATE.match(m.group(1))
        if s is None:
            continue
        lab = s.group(1)
        if lab.endswith("start device"):
            lab = "start device"
        out.append(_Life(m, lab))
    return out


def restart(d):
    """The controller restart in the debug capture D, read from node 0's lifecycle lines (every state line: query stop, stop,
    stop failed, cancel stop, the remove family, surprise removal, shutdown and every form of start device, qualified or not):
    exactly one query stop, the very next state line is "host: node 0 stop -> 0", the very next is "host: node 0 rdcuxhci
    start device -> 0"; before the query stop at least one and only successful "host: node 0 rdcuxhci start device -> 0"
    lines, after the start only shutdown lines; and exactly one
    counter block in the whole capture (mode, opened, fallbacks: three consecutive lines), lying between the query stop and
    the stop (no other fastpoll.mode, .opened or .fallbacks line anywhere). Returns a dict: ok, why, q (the query stop), stop,
    again, block (the match or None), blocks (the blocks between the query stop and the stop)."""
    life = _life(d)
    out = {"ok": False, "why": "no node 0 query stop", "q": None, "stop": None, "again": None, "block": None, "blocks": 0}
    qi = [i for i, m in enumerate(life) if m.label == "query stop"]
    if not qi:
        return out
    i = qi[0]
    out["q"] = life[i]
    if len(qi) != 1:
        out["why"] = "%d node 0 query stops (one restart is asked for)" % len(qi)
        return out
    if i + 2 >= len(life):
        out["why"] = "the query stop is not followed by a stop and a start"
        return out
    q, st, ag = life[i], life[i + 1], life[i + 2]
    out["stop"], out["again"] = st, ag
    if q.group(0) != "host: node 0 query stop -> 0" or st.group(0) != "host: node 0 stop -> 0":
        out["why"] = "the lines are %r then %r, not query stop -> 0 then stop -> 0" % (q.group(0), st.group(0))
        return out
    if ag.group(0) != "host: node 0 rdcuxhci start device -> 0":
        out["why"] = "the line after the stop is %r, not a start device -> 0" % ag.group(0)
        return out
    odd = [m.group(0) for m in life[:i] if m.group(0) != "host: node 0 rdcuxhci start device -> 0"] +         [m.group(0) for m in life[i + 3:] if m.label != "shutdown"]
    if odd:
        out["why"] = "another node 0 state line besides the one restart (before the query stop only the successful start device -> 0): %r" % odd[0]
        return out
    if i == 0:
        out["why"] = "no successful start device -> 0 of node 0 before the query stop"
        return out
    lines = len(_BLOCKLINE.findall(d))
    bl = [b for b in _BLOCK.finditer(d) if q.end() < b.start() and b.end() < st.start()]
    out["blocks"] = len(bl)
    if len(bl) != 1 or lines != 3:
        out["why"] = "%d counter blocks between the query stop and the stop, %d counter lines in the capture (one block of three)" % (len(bl), lines)
        return out
    out["block"] = bl[0]
    out["ok"] = True
    out["why"] = "query stop, stop, start device in order with one counter block between the first two"
    return out


def key_lines(text, key):
    """The lines of every section of the key KEY (exact key name, any case) in a REGEDIT4 export, one list per section; an
    empty list when the key has no section (or TEXT is None)."""
    if text is None:
        return []
    return [m.group(1).split(NL) for m in re.finditer(r"^\[" + re.escape(key) + r"\]\s*\n(.*?)(?=^\[|\Z)", text, re.I | re.M | re.S)]


def dword(text, key, name):
    """The REG_DWORD value NAME of the key KEY as an int, or None when the key or the value is absent, the name is assigned more
    than once over all the key's sections (or with another type), or its data is not dword:XXXXXXXX."""
    named = [x for sec in key_lines(text, key) for x in sec if re.match(r'^"' + re.escape(name) + r'"=', x, re.I)]
    if len(named) != 1:
        return None
    m = re.fullmatch(r'"' + re.escape(name) + r'"=dword:([0-9a-fA-F]{8})\s*', named[0], re.I)
    return int(m.group(1), 16) if m else None


def multi_sz(text, key, name):
    """The REG_MULTI_SZ value NAME of the key KEY (exact key name) in a REGEDIT4 export as a list of strings, or None when
    the key or value is absent or the data is malformed: every token two hex digits, the data ending in the list's two
    terminators (one NUL after the last string, one more to end the list) with nothing after them, no empty string
    inside. ANSI, or UTF-16 when every second byte is zero. Every section of the key is read: the name must be assigned
    once over all of them."""
    secs = key_lines(text, key)
    if not secs:
        return None
    # one assignment of the name over every section of the key, of any type: a second one (or one of another type) makes the
    # value ambiguous
    where = [(k, i) for k, lines in enumerate(secs) for i, x in enumerate(lines) if re.match(r'^"' + re.escape(name) + r'"=', x, re.I)]
    start = [(k, i) for k, i in where if re.match(r'^"' + re.escape(name) + r'"=hex\(7\):', secs[k][i], re.I)]
    if len(where) != 1 or len(start) != 1:
        return None
    lines = secs[start[0][0]]
    i = start[0][1]
    parts = [lines[i].split(":", 1)[1].strip()]
    while parts[-1].endswith(BS):
        # a continuation breaks the list only after a comma, between two complete byte tokens
        if not parts[-1][:-1].endswith(",") or i + 1 >= len(lines):
            return None
        parts[-1] = parts[-1][:-1]
        i += 1
        parts.append(lines[i].strip())
    body = "".join(parts)
    toks = body.split(",")
    if not toks or not all(re.fullmatch(r"[0-9a-fA-F]{2}", t) for t in toks):
        return None
    raw = bytes(int(t, 16) for t in toks)
    if len(raw) % 2 == 0 and len(raw) > 2 and all(v == 0 for v in raw[1::2]) and raw.endswith(b"\0\0\0\0"):
        txt = raw[:-4].decode("utf-16-le")
    elif raw.endswith(b"\0\0"):
        txt = raw[:-2].decode("latin-1")
    else:
        return None
    ids = txt.split(chr(0)) if txt else []
    return None if any(not x for x in ids) else ids
