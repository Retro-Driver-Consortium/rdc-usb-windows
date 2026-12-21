"""The single-run uninstall's reading (design record 0002 section 9.13), shared by the standalone
runner (x98/run_leg.py) and the gate's judge (judge_x98.py): one uninstall run armed the resume
(exit 3), no second run was made, the finishing service closed the journal at a later start, and
the variant's own claim holds. Pure functions of the rig's `single` record and the evidence text."""
import re

JOURNAL = "rdcusb\\uninstall"
RESULT = "rdcusb\\uninstallresult"


def parse_dump(text):
    """A regdump file. None when it is empty (unread); else {'journal': {name: value} or None,
    'result': {name: value} or None, 'rows': n}."""
    rows = [line.split("\t") for line in text.splitlines() if line.strip()]
    if not rows:
        return None
    out = {"journal": None, "result": None, "rows": len(rows)}
    for parts in rows:
        if len(parts) < 4:
            continue
        key = parts[0].lower()
        for slot, tail in (("journal", JOURNAL), ("result", RESULT)):
            if key.endswith(tail) and parts[2] != "absent":
                out[slot] = out[slot] or {}
                if parts[1]:
                    out[slot][parts[1]] = parts[3]
    return out


def journal_state(text):
    """None: no journal. 'unread': the dump is empty. Else the State value ('present' without one)."""
    dump = parse_dump(text)
    if dump is None:
        return "unread"
    if dump["journal"] is None:
        return None
    # The charge and the state share one value ("resuming:1"): the state is the part before the colon.
    return (dump["journal"].get("State") or "present").split(":")[0]


def attempts(text):
    """The charged attempts: the number after the colon of 'resuming:N', else the Attempts value."""
    journal = (parse_dump(text) or {}).get("journal") or {}
    state = journal.get("State", "")
    try:
        if ":" in state:
            return int(state.split(":", 1)[1])
        return int(journal.get("Attempts", ""))
    except ValueError:
        return None


def check(single, original, text, screen_exists):
    """(True|False|None, evidence). text(name) gives an evidence file's text, '' when missing."""
    if not isinstance(single, dict):
        return None, "no single-run record"
    variant = single.get("variant")
    resumes = single.get("resume") or []
    if single.get("first_exit") != 3:
        return False, f"the first uninstall run did not arm the resume (exit {single.get('first_exit')})"
    if original.get("uninstall_retry_exit") is not None:
        return False, "a second uninstall run was made"
    if not resumes or not single.get("closed"):
        return False, "the journal was not closed"
    closing = next((r for r in reversed(resumes) if r.get("state") is None
                    and str(r.get("boot", "")).startswith("resume")), None)
    if closing is None:
        return False, "no resume boot found the journal closed"
    label = "R" + closing["boot"][-1]
    dump = parse_dump(text(label + "JRN.TXT"))
    if dump is None or dump["journal"] is not None:
        return False, f"{label}JRN.TXT unread or the journal still there"
    if not (dump["result"] or {}).get("Result"):
        return False, f"{label}JRN.TXT holds no UninstallResult"
    if not text(label + "RUN.LOG").strip():
        return False, f"{label}RUN.LOG (the finishing service's log) is empty"
    detail = [f"closed at {closing['boot']}, result {dump['result']['Result'][:60]!r}"]
    if variant == "powerloss":
        if len(resumes) < 2 or resumes[0].get("state") != "power cut" or not resumes[0].get("qemu_alive"):
            return False, "the power was not cut on a running guest"
        # The service was running when the power went (the charge shares the state: 'resuming:N');
        # the journal survived and a later start closed it. The closing start may finish before
        # anyone logs on, so what the next logon sees (early state) is not asked for.
        before = str(resumes[0].get("early_state") or "").split(":")[0] or None
        count = attempts(text("R1ERL.TXT"))
        if before != "resuming" or count is None or not 1 <= count <= 3:
            return False, (f"the service was not shown running at the cut (state {before!r}, "
                           f"attempts {count})")
        detail.append(f"cut while resuming (attempt {count}); a later start closed the journal")
    elif variant == "nologon":
        first = resumes[0] if resumes else {}
        if (len(resumes) < 2 or not str(first.get("state", "")).startswith("idle")
                or first.get("shift_errors") != 0):
            return False, "the idle start was not made with Shift held"
        if first.get("helper_lines") == 0:
            # Nobody logged on: the journal was already closed when the next start logged on.
            early = parse_dump(text("R2ERL.TXT"))
            if (not screen_exists("resume1-logon-screen.png") or early is None
                    or early["journal"] is not None or not (early["result"] or {}).get("Result")):
                return False, "no logon at the idle start, but the journal was not shown closed after it"
            detail.append("closed with no logon at all")
        else:
            # A logon happened at the idle start (the XP base logs its sole blank-password account
            # on by itself; the leg adds a second account for this start, task 11.58): the leg
            # cannot show a finish with no logon. NOT READ, with what was seen.
            early = parse_dump(text("R1ERL.TXT"))
            done_early = (early is not None and early["journal"] is None
                          and bool((early["result"] or {}).get("Result")))
            return None, ("NOT READ: a logon happened at the idle start; "
                          f"the finish was {'complete' if done_early else 'not complete'} "
                          "when the first logon-launched step looked")
    elif variant == "setup":
        log = text("SETEARLY.LOG")
        if single.get("early_setup_exit") != 1 or "wait for the removal to finish" not in log:
            return False, f"Setup before the finish was not refused (exit {single.get('early_setup_exit')})"
        if single.get("reinstall_exit") not in (0, 3):
            return False, f"the reinstall after the finish ended {single.get('reinstall_exit')}"
        if not re.search(r"rdcuxhci", text("RIREG.TXT"), re.I) or journal_state(text("RIJRN.TXT")) is not None:
            return False, "the reinstall left no RDC controller service, or a journal"
        detail.append("Setup refused before, reinstall clean after")
    elif variant != "plain":
        return None, f"unknown variant {variant!r}"
    return True, "; ".join(detail)
