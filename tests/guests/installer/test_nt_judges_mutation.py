"""Mutation self-test of the NT 4.0 parity rig judges (task 19.1-R): inst_ntset.py, inst_ntfilt.py and inst_ntprn.py.

A judge is only worth its readings if it fails when the evidence is not there. This script takes a retained, passing
run folder for each judge (the rig's own run folder, as the queue's wrapper keeps it), checks that the judge passes it
as it is, then applies each mutation below to a copy (nothing is changed in the folder given) and checks that the
judge FAILS and that the check the mutation targets is among the ones that failed. A case names its check by words that
must identify exactly one check id of the judge (a check's text up to its first parenthesis); a failure of another
check is not credited. A judge that raises is a failure of the self-test whatever the case expects. It runs offline, needs no
guest, and exits 1 when any case is not as expected.

  python test_nt_judges_mutation.py --set RUN [--dbg RUN] [--filt RUN] [--plain RUN] [--prn RUN] [--fpf3 RUN] [--fpf4 RUN]
  python test_nt_judges_mutation.py --replay KIND=RUN ...   (KIND set2 set3 set4 dbg filt fpf2 fpf3 fpf4 prn: judge retained runs as they are)

  --set   a fast-poll settings run (RdcUsbFastPollFsLs 2, debug capture, mouse, snapshot)
  --dbg   the settings run that sets RdcUsbLogDebugView itself (the capture reading); with --set it also gives the
          non-fast baseline: the same run turned into an RdcUsbDmaStaging run (its value renamed in the guest's texts,
          "effective=" lines added to both captures) with the snapshot files of the --set run, judged as a
          no-debug-capture-asked run, so that the missing-log and missing-snapshot cases start from a passing run
  --filt  a hosted-filter run with a fast mode
  --plain a hosted-filter run with no fast mode (the filt case)
  --fpf3, --fpf4  the runs of fast modes 3 and 4 (with --filt: baselines, one change in each, and judged as the wrong mode)
  --prn   the printer run (printer-trace.jsonl and PRNNONCE.TXT in the folder)
The environment each judge reads is set here from --set-num, --filt-fast and --filt-bint (the readings' own: 2, 2, 16).
"""
import argparse
import hashlib
import importlib
import json
import os
import re
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
BS = chr(92)
NL = chr(10)
failures = []


def load(name, env):
    """Import the judge module fresh with ENV set (the judges read their environment when imported)."""
    for k in [k for k in os.environ if k.startswith("RDCU_SET_") or k.startswith("RDCU_FILT_")]:
        del os.environ[k]
    os.environ.update(env)
    for m in ("inst_ntset", "inst_ntfilt", "inst_ntprn", "ntparity_judge"):
        sys.modules.pop(m, None)
    return importlib.import_module(name)


def copy_run(src, dst):
    shutil.copytree(src, dst, ignore=shutil.ignore_patterns("*.png", "*.qcow2", "*.img", "R*HOST.TXT", "com1-*.log", "qemu-*.log"))


def rd(run, rel):
    with open(os.path.join(run, rel), "rb") as f:
        return re.sub(chr(13) + "+" + NL, NL, f.read().decode("latin-1"))


def wr(run, rel, text):
    with open(os.path.join(run, rel), "wb") as f:
        f.write(text.encode("latin-1"))


def sub1(run, rel, pat, repl, flags=re.M):
    t = rd(run, rel)
    new, n = re.subn(pat, lambda m: repl, t, count=1, flags=flags)
    if n != 1:
        raise RuntimeError("mutation did not apply: %s in %s" % (pat, rel))
    wr(run, rel, new)


def subn(run, rel, pat, repl, flags=re.M):
    t = rd(run, rel)
    new, n = re.subn(pat, lambda m: repl, t, flags=flags)
    if n < 1:
        raise RuntimeError("mutation did not apply: %s in %s" % (pat, rel))
    wr(run, rel, new)


def rm(run, *rels):
    for r in rels:
        os.remove(os.path.join(run, r))


def cid(text):
    """A check's id: its text up to the first parenthesis (what follows is the run's own values)."""
    return text.split(" (", 1)[0]


_CATALOGUE = {}


def catalogue(judge, run):
    """The ids of the checks the judge makes on the unmutated RUN (cached): a case's WANT is resolved against them."""
    key = (id(judge), run)
    if key not in _CATALOGUE:
        ids = [cid(w) for w, _ in judge(run)]
        dup = sorted(set(i for i in ids if ids.count(i) > 1))
        _CATALOGUE[key] = (ids, dup)
    return _CATALOGUE[key]


def resolve(judge, run, want):
    """The one check id WANT names: an id equal to it, else the one id holding it. Raises when no id or several do."""
    ids, dup = catalogue(judge, run)
    exact = [i for i in ids if i == want]
    hit = exact or sorted(set(i for i in ids if want in i))
    if len(hit) != 1:
        raise RuntimeError("the expected check %r names %d check ids of the judge: %s" % (want, len(hit), "; ".join(hit)))
    if hit[0] in dup:
        raise RuntimeError("the check id %r is used by more than one check" % hit[0])
    return hit[0]


def case(label, judge, run, mutate, expect_pass, tmp, want=None):
    """Judge a copy of RUN after MUTATE. EXPECT_PASS False: the judge must fail and, when WANT is given, the check WANT names (its
    id, resolved against the judge's checks on the unmutated run; it must name exactly one) must be among the failed ones: a
    failure of another check does not count."""
    work = os.path.join(tmp, re.sub(r"[^A-Za-z0-9]+", "_", label)[:60])
    copy_run(run, work)
    raised = None
    wid = None
    try:
        if want is not None and not expect_pass:
            wid = resolve(judge, run, want)
        if mutate is not None:
            mutate(work)
        checks = judge(work)
        if not checks:
            raise RuntimeError("the judge made no check")
        bad = [w for w, p in checks if not p]
        ok = not bad
    except Exception as e:  # a judge that raises is a failure of the self-test, whatever the case expects
        raised, ok, bad = e, False, ["judge raised %r" % (e,)]
    good = raised is None and ok == expect_pass and (expect_pass or wid is None or any(cid(b) == wid for b in bad))
    why = ""
    if raised is not None:
        why = " (the judge raised)"
    elif not expect_pass and not ok and wid is not None and not any(cid(b) == wid for b in bad):
        why = " (failed, but not on the check %r)" % wid
    print("%s  %-72s %s%s%s" % ("ok  " if good else "FAIL", label, "judge PASSED" if ok else "judge FAILED", why,
                                "" if ok or not bad else " [" + "; ".join(b[:80] for b in bad[:2]) + (" ..." if len(bad) > 2 else "") + "]"))
    if not good:
        failures.append(label)
    shutil.rmtree(work, ignore_errors=True)


def hw_text(raw):
    return ",".join("%02x" % b for b in raw)


def set_hw(run, raw):
    """Replace the HardwareIds value (RAW bytes as the export writes them, two-digit tokens, one line)."""
    t = rd(run, "floppy1/RFILT.TXT")
    lines = t.split(NL)
    i = [k for k, l in enumerate(lines) if l.startswith('"HardwareIds"=hex(7):')][0]
    j = i
    while lines[j].endswith(BS):
        j += 1
    lines[i:j + 1] = ['"HardwareIds"=hex(7):' + hw_text(raw)]
    wr(run, "floppy1/RFILT.TXT", NL.join(lines))


def ids_raw(ids, term=True):
    raw = b"".join(x.encode("ascii") + b"\0" for x in ids)
    return raw + (b"\0" if term else b"")


def make_dma_baseline(dbg, poll, dst):
    """A passing non-fast settings run for RdcUsbDmaStaging=1, made from the --dbg run (value renamed in the guest's texts,
    the driver's "effective=" trace lines added to both captures) and the --set run's snapshot files."""
    copy_run(dbg, dst)
    for rel in ("floppy1/R5RDC.TXT", "floppy2/R6RDC.TXT", "floppy1/SHOW.TXT", "floppy2/UNINLOG.TXT", "floppy1/SETV.TXT", "floppy1/SETVLOG.TXT"):
        if os.path.exists(os.path.join(dst, rel)):
            wr(dst, rel, rd(dst, rel).replace("RdcUsbLogDebugView", "RdcUsbDmaStaging"))
    wr(dst, "debugcon1.log", rd(dst, "debugcon1.log") + "RdcUsbDmaStaging, effective=00000000" + NL)
    wr(dst, "debugcon2.log", rd(dst, "debugcon2.log") + "RdcUsbDmaStaging, effective=00000001" + NL)
    for f in ("SNAP.TXT", "SNAPDIR.TXT", "SNAPX.TXT", "FPSNAPT0.TXT", "FPSNAPD0.TXT", "RESTART.TXT", "RESTARTX.TXT", "TREE4.TXT", "TREE5.TXT", "TREE5X.TXT"):
        shutil.copyfile(os.path.join(poll, "floppy2", f), os.path.join(dst, "floppy2", f))


def run_set(a, tmp):
    env = {"RDCU_SET_NAME": "RdcUsbFastPollFsLs", "RDCU_SET_NUM": str(a.set_num), "RDCU_SET_MOUSE": "1", "RDCU_SET_DBGVIEW": "1", "RDCU_SET_SNAP": "1"}
    N = load("inst_ntset", env)
    j = lambda r: N.checks("j1", r)[0]
    s = a.set
    case("set: the run as retained", j, s, None, True, tmp)
    case("set: both debug logs deleted", j, s, lambda r: rm(r, "debugcon1.log", "debugcon2.log"), False, tmp, "controller's log")
    case("set: fallbacks=1 in the block", j, s, lambda r: sub1(r, "debugcon2.log", r"^fastpoll[.]fallbacks=0{7}0$", "fastpoll.fallbacks=00000001"), False, tmp, "fallbacks=0")
    case("set: opened=1 in the block", j, s, lambda r: sub1(r, "debugcon2.log", r"^fastpoll[.]opened=0{7}0$", "fastpoll.opened=00000001"), False, tmp, "fastpoll.opened=0")
    case("set: mode read as 1 in the block", j, s, lambda r: sub1(r, "debugcon2.log", r"^fastpoll[.]mode=0{7}%d$" % a.set_num, "fastpoll.mode=00000001"), False, tmp, "fastpoll.mode=")
    case("set: the block's mode line removed", j, s, lambda r: sub1(r, "debugcon2.log", r"^fastpoll[.]mode=[0-9A-F]{8}\n", ""), False, tmp, "lifecycle")
    case("set: both controller stop lines removed (block kept)", j, s,
         lambda r: [sub1(r, "debugcon2.log", p, "") for p in (r"^host: node 0 query stop -> 0\n", r"^host: node 0 stop -> 0\n")], False, tmp, "lifecycle")
    case("set: the stop answered 1 (a failed stop, block kept)", j, s, lambda r: sub1(r, "debugcon2.log", r"^host: node 0 stop -> 0$", "host: node 0 stop -> 1"), False, tmp, "lifecycle")
    case("set: a second query stop before the stop", j, s,
         lambda r: sub1(r, "debugcon2.log", r"^(host: node 0 query stop -> 0)$", "host: node 0 query stop -> 0" + NL + "host: node 0 query stop -> 0"), False, tmp, "lifecycle")
    case("set: no start device after the stop", j, s,
         lambda r: wr(r, "debugcon2.log", re.sub(r"^host: node 0 rdcuxhci start device -> 0\n(?!.*^host: node 0 rdcuxhci start device -> 0\n)", "", rd(r, "debugcon2.log"), count=1, flags=re.M | re.S)), False, tmp, "lifecycle")
    case("set: the block moved before the query stop", j, s, lambda r: wr(r, "debugcon2.log", _move_block_first(rd(r, "debugcon2.log"))), False, tmp, "lifecycle")
    case("set: the restart's start line names another driver (rdcuehci)", j, s,
         lambda r: wr(r, "debugcon2.log", _rename_last_start(rd(r, "debugcon2.log"))), False, tmp, "lifecycle")
    case("set: after the restart one HID row twice, the other missing", j, s, lambda r: wr(r, "floppy2/TREE5.TXT", _dup_tree_row(rd(r, "floppy2/TREE5.TXT")).replace("rdcuhdu lower:hidusbf", "rdcuhdu")), False, tmp, "started on rdcuhdu again")
    case("set: snapshot T0 with one port row repeated", j, s, lambda r: _dup_port_rows(r), False, tmp, "FPSNAP.T0 is the driver's snapshot")
    case("set: snapshot D0 says the dump was not taken", j, s, lambda r: _dump_not_taken(r), False, tmp, "FPSNAP.D0 is the device report")
    case("set: restart exit code 1", j, s, lambda r: wr(r, "floppy2/RESTARTX.TXT", "1" + chr(13) + NL), False, tmp, "start 2: HOSTCTL restart 0 exit 0")
    case("set: restart exit code file missing", j, s, lambda r: rm(r, "floppy2/RESTARTX.TXT"), False, tmp, "start 2: HOSTCTL restart 0 exit 0")
    case("set: snapshot files emptied", j, s, lambda r: [wr(r, "floppy2/" + f, "") for f in ("FPSNAPT0.TXT", "FPSNAPD0.TXT")], False, tmp, "FPSNAP.T0 is the driver's snapshot")
    case("set: snapshot T0 replaced by its markers and padding", j, s,
         lambda r: _pad_snapshot(r, "FPSNAPT0.TXT", "rdcuxhci snapshot" + NL + "schema 6, 104-byte header" + NL + "build flavour release" + NL
                                 + "registry values, as the driver read them at its last start:" + NL + "RdcUsbLogDebugView read" + NL), False, tmp, "FPSNAP.T0")
    case("set: snapshot D0 replaced by its markers and padding", j, s,
         lambda r: _pad_snapshot(r, "FPSNAPD0.TXT", "rdcuxhci device report" + NL + "devices - every PCI xHCI controller" + NL + "installed files - size" + NL + "dump result" + NL), False, tmp, "FPSNAP.D0 is the device report")
    case("set: snapshot D0 cut short (no end line)", j, s, lambda r: _cut_snapshot(r, "FPSNAPD0.TXT"), False, tmp, "FPSNAP.D0 is the device report")
    case("set: snapshot T0 size differs from the directory row", j, s, lambda r: wr(r, "floppy2/FPSNAPT0.TXT", rd(r, "floppy2/FPSNAPT0.TXT") + " "), False, tmp, "the directory rows list")
    case("set: snapshot step output missing", j, s, lambda r: rm(r, "floppy2/SNAP.TXT", "floppy2/SNAPDIR.TXT", "floppy2/SNAPX.TXT"), False, tmp, "the Tree's snapshot was written")
    case("set: the value gone from the key after the restart", j, s, lambda r: wr(r, "floppy2/R6RDC.TXT", "REGEDIT4" + NL), False, tmp, "still")
    # the restart's lifecycle: every node 0 state line counts, a failed stop is no stop, one counter block in the whole capture
    life = "start 2: the capture holds the restart's lifecycle"
    d2 = "debugcon2.log"
    case("set: a node 0 shutdown between the stop and the start", j, s,
         lambda r: sub1(r, d2, r"^(host: node 0 stop -> 0)$", "host: node 0 stop -> 0" + NL + "host: node 0 shutdown power -> 0"), False, tmp, life)
    case("set: a failed qualified start (function rdcuxhci start device) after the stop", j, s,
         lambda r: sub1(r, d2, r"^(host: node 0 stop -> 0)$", "host: node 0 stop -> 0" + NL + "host: node 0 function rdcuxhci start device -> c0000001"), False, tmp, life)
    case("set: 'stop failed -> 0' instead of the stop", j, s,
         lambda r: sub1(r, d2, r"^host: node 0 stop -> 0$", "host: node 0 stop failed -> 0"), False, tmp, life)
    case("set: a second, partial counter block contradicting the first", j, s,
         lambda r: sub1(r, d2, r"^(host: node 0 stop -> 0)$", "fastpoll.mode=00000004" + NL + "fastpoll.opened=00000001" + NL + "host: node 0 stop -> 0"), False, tmp, life)
    case("set: a second complete counter block after the restart", j, s,
         lambda r: wr(r, d2, rd(r, d2) + "fastpoll.mode=00000002" + NL + "fastpoll.opened=00000000" + NL + "fastpoll.fallbacks=00000000" + NL), False, tmp, life)
    case("set: a node 0 stop line before the query stop", j, s,
         lambda r: sub1(r, d2, r"^(host: node 0 query stop -> 0)$", "host: node 0 stop -> 0" + NL + "host: node 0 query stop -> 0"), False, tmp, life)
    case("set: HOSTCTL restart printed a failed status", j, s, lambda r: wr(r, "floppy2/RESTART.TXT", "restart 0: status c0000001" + chr(13) + NL), False, tmp, "start 2: HOSTCTL restart 0 printed its status line")
    case("set: HOSTCTL tree after the restart exit code 1", j, s, lambda r: wr(r, "floppy2/TREE5X.TXT", "1" + chr(13) + NL), False, tmp, "start 2: HOSTCTL tree after the restart exit 0")
    case("set: HOSTCTL tree after the restart exit code file missing", j, s, lambda r: rm(r, "floppy2/TREE5X.TXT"), False, tmp, "start 2: HOSTCTL tree after the restart exit 0")
    inst = "start 2: after the restart the mouse and the keyboard are started on rdcuhdu again"
    case("set: after the restart other HID instances started", j, s, lambda r: subn(r, "floppy2/TREE5.TXT", r"\[[0-9]+-", "[99999-"), False, tmp, inst)
    case("set: after the restart the tree has no HID rows", j, s, lambda r: wr(r, "floppy2/TREE5.TXT", "".join(x + NL for x in rd(r, "floppy2/TREE5.TXT").split(NL) if " rdcuhdu " not in x)), False, tmp, inst)
    case("set: after the restart two HID rows on node 4 and node 04", j, s, lambda r: sub1(r, "floppy2/TREE5.TXT", r"^(\s*)5( started rdcuhdu)", "    04" + " started rdcuhdu"), False, tmp, inst)
    case("set: INSTX (the install's exit) is 1", j, s, lambda r: wr(r, "floppy1/INSTX.TXT", "1" + chr(13) + NL), False, tmp, "/yes exit 0")
    case("set: /set exit code 0 instead of 3", j, s, lambda r: wr(r, "floppy1/SETVX.TXT", "0" + chr(13) + NL), False, tmp, "/set RdcUsbFastPollFsLs=2 exit 3")
    case("set: /set /show output missing", j, s, lambda r: rm(r, "floppy1/SHOW.TXT"), False, tmp, "/set /show lists the value as set")
    case("set: the uninstall's log has no deleted-value line", j, s, lambda r: subn(r, "floppy2/UNINLOG.TXT", r"^[^\n]*RdcUsbFastPollFsLs: the saved\n[^\n]*value (is|was) deleted[^\n]*\n", ""), False, tmp, "the uninstall deleted this value")
    case("set: the key exported after the uninstall still holds the value", j, s, lambda r: wr(r, "floppy2/R7RDC.TXT", rd(r, "floppy2/R6RDC.TXT")), False, tmp, "no RdcUsbFastPollFsLs value left")
    # snapshot T0 and D0: single in-place changes, the directory rows' sizes kept in step
    t0id, d0id = "FPSNAP.T0 is the driver's snapshot", "FPSNAP.D0 is the device report"
    case("set: snapshot T0, port 3's row replaced by port 1's row", j, s, lambda r: _swap_row(r, "FPSNAPT0.TXT", r"^\s+3\s+[0-9A-F]{8}\s+[01]\s+[01][^\n]*$", r"^\s+1\s+[0-9A-F]{8}\s+[01]\s+[01][^\n]*$"), False, tmp, t0id)
    case("set: snapshot T0, slot 2's row replaced by slot 1's row", j, s, lambda r: _swap_row(r, "FPSNAPT0.TXT", r"^\s+2\s+2\s+[0-9]+\s+[0-9]+\s+configured[^\n]*$", r"^\s+1\s+1\s+[0-9]+\s+[0-9]+\s+configured[^\n]*$"), False, tmp, t0id)
    case("set: snapshot T0, port 4's row removed", j, s, lambda r: _edit_snap(r, "FPSNAPT0.TXT", lambda t: re.sub(r"^\s+4\s+000002A0[^\n]*\n", "", t, count=1, flags=re.M)), False, tmp, t0id)
    case("set: snapshot T0, the schema header 0 bytes", j, s, lambda r: _edit_snap(r, "FPSNAPT0.TXT", lambda t: t.replace("schema             6, 104-byte header", "schema             6, 0-byte header")), False, tmp, t0id)
    case("set: snapshot T0, port 1 CCS column 0 with PORTSC 603", j, s, lambda r: _edit_snap(r, "FPSNAPT0.TXT", lambda t: re.sub(r"^(\s+1\s+00000603\s+1\s+)1(\s)", lambda m: m.group(1) + "0" + m.group(2), t, count=1, flags=re.M)), False, tmp, t0id)
    case("set: snapshot T0, the footer's tear detector differs from the header's", j, s, lambda r: _edit_snap(r, "FPSNAPT0.TXT", lambda t: t.replace("coherence: tear detector 661,", "coherence: tear detector 662,")), False, tmp, t0id)
    case("set: snapshot T0, the slot count line says 3 devices", j, s, lambda r: _edit_snap(r, "FPSNAPT0.TXT", lambda t: t.replace("(2 device(s) hold a slot.", "(3 device(s) hold a slot.")), False, tmp, t0id)
    case("set: snapshot D0, the rdcuxhci.sys record is 'rdcuxhci.sys x' only", j, s, lambda r: _edit_snap(r, "FPSNAPD0.TXT", lambda t: re.sub(r"^(\s*)rdcuxhci[.]sys\s+\S+\n\s+present[^\n]*\n\s+SHA-256 [0-9a-f]{64}\n", lambda m: m.group(1) + "rdcuxhci.sys x" + NL, t, count=1, flags=re.M)), False, tmp, d0id)
    case("set: snapshot D0, rdcuxhci.sys's SHA-256 line removed", j, s, lambda r: _edit_snap(r, "FPSNAPD0.TXT", lambda t: re.sub(r"^\s+SHA-256 [0-9a-f]{64}\n", "", t, count=1, flags=re.M)), False, tmp, d0id)
    case("set: snapshot D0, rdcuxhci.sys version differs from T0's driver file", j, s, lambda r: _edit_snap(r, "FPSNAPD0.TXT", lambda t: t.replace("bytes, version 0.1.3.0", "bytes, version 0.1.2.0", 1)), False, tmp, d0id)
    case("set: snapshot D0, usbd.sys record removed", j, s, lambda r: _edit_snap(r, "FPSNAPD0.TXT", lambda t: re.sub(r"^\s*usbd[.]sys\s+\S+\n\s+present[^\n]*\n\s+SHA-256 [0-9a-f]{64}\n", "", t, count=1, flags=re.M)), False, tmp, d0id)
    # fragments, a restart without its first start, the whole key read, the value absent after the uninstall
    case("set: snapshot T0 cut to 1000 bytes, then a fake last line", j, s, lambda r: _edit_snap(r, "FPSNAPT0.TXT", lambda t: t[:1000] + NL + "fake field." + NL), False, tmp, t0id)
    case("set: snapshot T0, the port table heading removed", j, s, lambda r: _edit_snap(r, "FPSNAPT0.TXT", lambda t: re.sub(r"^\s+port\s+PORTSC[^\n]*\n", "", t, count=1, flags=re.M)), False, tmp, t0id)
    case("set: snapshot T0, the slot table heading removed", j, s, lambda r: _edit_snap(r, "FPSNAPT0.TXT", lambda t: re.sub(r"^\s+slot\s+port\s+route[^\n]*\n", "", t, count=1, flags=re.M)), False, tmp, t0id)
    case("set: snapshot T0, the footer ends in a fake field", j, s, lambda r: _edit_snap(r, "FPSNAPT0.TXT", lambda t: re.sub(r"every\s+field[.]\s*$", "every fake field." + NL, t)), False, tmp, t0id)
    case("set: snapshot D0, the device result removed", j, s, lambda r: _edit_snap(r, "FPSNAPD0.TXT", lambda t: re.sub(r"^    none found:[^\n]*\n[^\n]*\n", "", t, count=1, flags=re.M)), False, tmp, d0id)
    # the tool's own enumeration-failure lines (src/tree/rdcu_tr_snap.c write_dev_devices) in place of the genuine "none found" result
    case("set: snapshot D0, cfgmgr32 enumeration failed (not read, zero devnodes looked at)", j, s, lambda r: _edit_snap(r, "FPSNAPD0.TXT", _enum_failed), False, tmp, d0id)
    case("set: snapshot D0, a 'not read' line with the genuine result kept", j, s, lambda r: _edit_snap(r, "FPSNAPD0.TXT", lambda t: t.replace("    (read through cfgmgr32.dll)" + NL, "    configuration manager: not read: CM_Locate_DevNodeA answered 3" + NL, 1)), False, tmp, d0id)
    case("set: snapshot D0, the result looked at no devnode", j, s, lambda r: _edit_snap(r, "FPSNAPD0.TXT", lambda t: t.replace("(28 devnodes looked at)", "(0 devnodes looked at)", 1)), False, tmp, d0id)
    case("set: snapshot D0, both driver hashes zero", j, s, lambda r: _edit_snap(r, "FPSNAPD0.TXT", lambda t: re.sub(r"SHA-256 [0-9a-f]{64}", "SHA-256 " + "0" * 64, t)), False, tmp, d0id)
    case("set: snapshot D0, rdcuxhci.sys's hash is not the package's", j, s, lambda r: _edit_snap(r, "FPSNAPD0.TXT", lambda t: re.sub(r"SHA-256 ([0-9a-f])", lambda m: "SHA-256 " + ("1" if m.group(1) == "0" else "0"), t, count=1)), False, tmp, d0id)
    case("set: no successful start device before the query stop (the first start removed)", j, s,
         lambda r: sub1(r, d2, r"^host: node 0 rdcuxhci start device -> 0\n", ""), False, tmp, life)
    case("set: a failed qualified start as the only start before the query stop", j, s,
         lambda r: sub1(r, d2, r"^host: node 0 rdcuxhci start device -> 0$", "host: node 0 function rdcuxhci start device -> c0000001"), False, tmp, life)
    case("set: the two HID rows before the restart on node 2 and node 02", j, s, lambda r: sub1(r, "floppy2/TREE4.TXT", r"^(\s*)3( started rdcuhdu)", "   02 started rdcuhdu"), False, tmp, inst)
    rk = "[HKEY_LOCAL_MACHINE" + BS + "SYSTEM" + BS + "CurrentControlSet" + BS + "Services" + BS + "RdcUsb]" + NL
    case("set: a second Services\\RdcUsb section with another number after the /set", j, s,
         lambda r: wr(r, "floppy1/R5RDC.TXT", rd(r, "floppy1/R5RDC.TXT") + rk + '"RdcUsbFastPollFsLs"=dword:00000003' + NL), False, tmp, "the value is %d in Services" % a.set_num)
    case("set: the value still in the key after the uninstall with another number", j, s,
         lambda r: wr(r, "floppy2/R7RDC.TXT", "REGEDIT4" + NL + NL + rk + '"RdcUsbFastPollFsLs"=dword:00000003' + NL), False, tmp, "no RdcUsbFastPollFsLs value left")
    case("set: the value in a second section after the uninstall", j, s,
         lambda r: wr(r, "floppy2/R7RDC.TXT", "REGEDIT4" + NL + NL + rk + '"Other"=dword:00000001' + NL + NL + rk + '"RdcUsbFastPollFsLs"=hex:01' + NL), False, tmp, "no RdcUsbFastPollFsLs value left")
    # fast poll without RDCU_SET_DBGVIEW is judged as a debug-capture run all the same (it always asks for the capture)
    Nf = load("inst_ntset", {"RDCU_SET_NAME": "RdcUsbFastPollFsLs", "RDCU_SET_NUM": str(a.set_num), "RDCU_SET_MOUSE": "1", "RDCU_SET_SNAP": "1"})
    jf = lambda r: Nf.checks("j1", r)[0]
    case("set without DBGVIEW in the environment: the run as retained", jf, s, None, True, tmp)
    case("set without DBGVIEW in the environment: opened=1 in the block", jf, s, lambda r: sub1(r, "debugcon2.log", r"^fastpoll[.]opened=0{7}0$", "fastpoll.opened=00000001"), False, tmp, "start 2: that block reads fastpoll.opened=0")
    # non-fast runs: a passing RdcUsbDmaStaging baseline made from the --dbg run
    if a.dbg:
        base = os.path.join(tmp, "dmabase")
        make_dma_baseline(a.dbg, s, base)
        N2 = load("inst_ntset", {"RDCU_SET_NAME": "RdcUsbDmaStaging", "RDCU_SET_NUM": "1", "RDCU_SET_SNAP": "1", "RDCU_SET_MOUSE": "1"})
        j2 = lambda r: N2.checks("j1", r)[0]
        case("dma: the baseline (no debug capture asked, snapshot asked) as made", j2, base, None, True, tmp)
        case("dma: both debug logs deleted", j2, base, lambda r: rm(r, "debugcon1.log", "debugcon2.log"), False, tmp, "start 2: the driver's settings trace")
        case("dma: two empty debug logs", j2, base, lambda r: [wr(r, f, "") for f in ("debugcon1.log", "debugcon2.log")], False, tmp, "start 2: the driver's settings trace")
        case("dma: start 2 log without the trace", j2, base, lambda r: wr(r, "debugcon2.log", rd(r, "debugcon2.log").replace("effective=00000001", "")), False, tmp, "start 2: the driver's settings trace")
        case("dma: snapshot output missing", j2, base, lambda r: rm(r, "floppy2/SNAP.TXT", "floppy2/SNAPDIR.TXT", "floppy2/SNAPX.TXT", "floppy2/FPSNAPT0.TXT", "floppy2/FPSNAPD0.TXT"), False, tmp, "the Tree's snapshot was written")
        case("dma: restart exit code 1 (a snapshot run without the fast-poll steps)", j2, base, lambda r: wr(r, "floppy2/RESTARTX.TXT", "1" + chr(13) + NL), False, tmp, "start 2: HOSTCTL restart 0 exit 0")
        case("dma: no tree after the restart", j2, base, lambda r: rm(r, "floppy2/TREE5.TXT"), False, tmp, "start 2: after the restart the mouse and the keyboard are started")
        N5 = load("inst_ntset", {"RDCU_SET_NAME": "RdcUsbDmaStaging", "RDCU_SET_NUM": "1", "RDCU_SET_SNAP": "1", "RDCU_SET_MOUSE": "1", "RDCU_SET_DBGVIEW": "1"})
        j5 = lambda r: N5.checks("j1", r)[0]
        case("dma with the debug capture: the baseline as made", j5, base, None, True, tmp)
        case("dma with the debug capture: start 2 log without the trace", j5, base, lambda r: wr(r, "debugcon2.log", rd(r, "debugcon2.log").replace("effective=00000001", "")), False, tmp, "start 2: the driver's settings trace")
        case("dma with the debug capture: the driver read 0 after the restart", j5, base, lambda r: wr(r, "debugcon2.log", rd(r, "debugcon2.log").replace("effective=00000001", "effective=00000000")), False, tmp, "after the restart the driver reads")
        case("dma: snapshot files padded", j2, base, lambda r: _pad_snapshot(r, "FPSNAPT0.TXT", "rdcuxhci snapshot" + NL), False, tmp, "FPSNAP.T0")
        N4 = load("inst_ntset", {"RDCU_SET_NAME": "RdcUsbDmaStaging", "RDCU_SET_NUM": "1", "RDCU_SET_RELEASE": "1", "RDCU_SET_MOUSE": "1"})
        j4 = lambda r: N4.checks("j1", r)[0]
        # declared release flavour: the baseline's logs hold the trace, so the declared flavour fails it; the logs removed
        # of the trace and then deleted: both empty passes that check, both missing does not
        def rel_empty(r):
            for f in ("debugcon1.log", "debugcon2.log"):
                wr(r, f, "")
        case("dma, declared release flavour: the logs hold the trace", j4, base, None, False, tmp, "release flavour")
        case("dma, declared release flavour: both logs deleted", j4, base, lambda r: rm(r, "debugcon1.log", "debugcon2.log"), False, tmp, "release flavour")
        def release_only(r):
            got = [x for x in j4(r) if x[0].startswith("release flavour")]
            if len(got) != 1:
                raise RuntimeError("expected one release-flavour check, found %d" % len(got))
            return got
        case("dma, declared release flavour: the logs empty (the check itself passes)", release_only, base, rel_empty, True, tmp)


def _row_size(dirtext, ext, size):
    """The directory listing with the size of FPSNAP.EXT's row set to SIZE (exactly one row must change)."""
    new, n = re.subn(r"[0-9][0-9,]*(\s+FPSNAP[.]%s)" % ext, lambda m: "{:,}".format(size) + m.group(1), dirtext)
    if n != 1:
        raise RuntimeError("no single FPSNAP.%s row in the listing" % ext)
    return new


def _pad_snapshot(r, name, marker_text, size=None):
    """Replace a snapshot copy by marker text plus junk, and make the directory row's size agree so that only the content is judged."""
    body = marker_text + "x" * 20000
    wr(r, "floppy2/" + name, body)
    ext = "T0" if "T0" in name else "D0"
    t = rd(r, "floppy2/SNAPDIR.TXT")
    wr(r, "floppy2/SNAPDIR.TXT", _row_size(t, ext, len(body)))


def _edit_snap(r, name, fn):
    """Change a snapshot copy with FN (text to text, exactly one change) and put the new size in the directory row."""
    t = rd(r, "floppy2/" + name)
    t2 = fn(t)
    if t2 == t:
        raise RuntimeError("mutation did not apply to " + name)
    wr(r, "floppy2/" + name, t2)
    ext = "T0" if "T0" in name else "D0"
    wr(r, "floppy2/SNAPDIR.TXT", _row_size(rd(r, "floppy2/SNAPDIR.TXT"), ext, len(t2)))


def _swap_row(r, name, victim, donor):
    """The one row matching VICTIM replaced by the text of the one row matching DONOR (a single row changed in place)."""
    def fn(t):
        v, d = re.search(victim, t, re.M), re.search(donor, t, re.M)
        if v is None or d is None:
            raise RuntimeError("row not found")
        return t[:v.start()] + d.group(0) + t[v.end():]
    _edit_snap(r, name, fn)


def _dup_port_rows(r):
    """Port 3's row replaced by port 1's row, in place (one row repeated, the others as they were)."""
    _swap_row(r, "FPSNAPT0.TXT", r"^\s+3\s+[0-9A-F]{8}\s+[01]\s+[01][^\n]*$", r"^\s+1\s+[0-9A-F]{8}\s+[01]\s+[01][^\n]*$")


def _enum_failed(t):
    """The device section as RDCUTR32 writes it when CM_Locate_DevNodeA fails and the 98 SE registry fallback is absent."""
    return re.sub(r"^    [(]read through cfgmgr32[.]dll[)]@n@n    none found:[^@n]*@n[^@n]*@n".replace("@n", BS + "n"),
                  lambda m: ("    configuration manager: not read: CM_Locate_DevNodeA answered 3" + NL +
                             "    HKEY_DYN_DATA" + BS + "Config Manager" + BS + "Enum: not read either (it exists on 98 SE and ME only)" + NL + NL +
                             "    none found: no PCI xHCI controller and no devnode driven by rdcuxhci.sys or" + NL +
                             "    rdcuas.sys (0 devnodes looked at)" + NL), t, count=1, flags=re.M)


def _dump_not_taken(r):
    t = rd(r, "floppy2/FPSNAPD0.TXT")
    t2 = re.sub(r"^(\s*dump\s+)taken: FPSNAP[.]TXT complete", lambda m: m.group(1) + "NOT taken: FPSNAP.TXT incomplete", t, flags=re.M)
    assert t2 != t
    wr(r, "floppy2/FPSNAPD0.TXT", t2)
    d = rd(r, "floppy2/SNAPDIR.TXT")
    wr(r, "floppy2/SNAPDIR.TXT", _row_size(d, "D0", len(t2)))


def _cut_snapshot(r, name):
    t = rd(r, "floppy2/" + name)
    k = t.rindex("end of device report")
    wr(r, "floppy2/" + name, t[:k])
    ext = "T0" if "T0" in name else "D0"
    d = rd(r, "floppy2/SNAPDIR.TXT")
    wr(r, "floppy2/SNAPDIR.TXT", _row_size(d, ext, k))


def run_dbg(a, tmp):
    N = load("inst_ntset", {"RDCU_SET_NAME": "RdcUsbLogDebugView", "RDCU_SET_NUM": "1"})
    j = lambda r: N.checks("j1", r)[0]
    case("dbg: the run as retained", j, a.dbg, None, True, tmp)
    case("dbg: both debug logs deleted", j, a.dbg, lambda r: rm(r, "debugcon1.log", "debugcon2.log"), False, tmp, "controller's log")
    case("dbg: start 2 log emptied", j, a.dbg, lambda r: wr(r, "debugcon2.log", ""), False, tmp, "controller's log")
    case("dbg: start 1 log already holds the controller's log", j, a.dbg,
         lambda r: wr(r, "debugcon1.log", rd(r, "debugcon1.log") + "hc.version=00000001" + NL), False, tmp, "start 1: before the /set, no controller log line")


def run_filt(a, tmp):
    N = load("inst_ntfilt", {"RDCU_FILT_FAST": str(a.filt_fast), "RDCU_FILT_BINT": str(a.filt_bint)})
    j = N.filt_checks
    d = "debugcon1.log"
    f = a.filt
    case("filt: the run as retained", j, f, None, True, tmp)
    case("filt: restart lifecycle lines removed", j, f,
         lambda r: [sub1(r, d, p, "") for p in (r"^host: node 0 query stop -> 0\n", r"^host: node 0 stop -> 0\n")], False, tmp, "lifecycle")
    case("filt: only the query stop line removed", j, f, lambda r: sub1(r, d, r"^host: node 0 query stop -> 0\n", ""), False, tmp, "lifecycle")
    case("filt: the stop line removed", j, f, lambda r: sub1(r, d, r"^host: node 0 stop -> 0\n", ""), False, tmp, "lifecycle")
    case("filt: the stop answered 1, a second query stop and a good stop after it (two attempts)", j, f,
         lambda r: sub1(r, d, r"^host: node 0 stop -> 0$", "host: node 0 stop -> 1" + NL + "host: node 0 query stop -> 0" + NL + "host: node 0 stop -> 0"), False, tmp, "lifecycle")
    case("filt: the start after the stop removed (last occurrence)", j, f,
         lambda r: wr(r, d, re.sub(r"^host: node 0 rdcuxhci start device -> 0\n(?!.*^host: node 0 rdcuxhci start device -> 0\n)", "", rd(r, d), count=1, flags=re.M | re.S)), False, tmp, "lifecycle")
    case("filt: filter AddDevice lines removed", j, f,
         lambda r: wr(r, d, re.sub(r"^host: node [0-9]+ lower filter hidusbf AddDevice -> 0\n", "", rd(r, d), flags=re.M)), False, tmp, "the filter's AddDevice returned 0 on exactly the two HID nodes")
    case("filt: filter AddDevice on unrelated nodes", j, f,
         lambda r: wr(r, d, re.sub(r"^host: node ([0-9]+) lower filter hidusbf AddDevice -> 0$", lambda m: "host: node 9%s lower filter hidusbf AddDevice -> 0" % m.group(1), rd(r, d), flags=re.M)), False, tmp, "the filter's AddDevice returned 0 on exactly the two HID nodes")
    case("filt: one open note's slot changed to 7F", j, f, lambda r: sub1(r, d, r"^fastpoll[.]open=[0-9A-F]{2}", "fastpoll.open=7F"), False, tmp, "open notes")
    case("filt: both open notes on slot 7F and 7E", j, f,
         lambda r: [sub1(r, d, r"^fastpoll[.]open=0[12]", "fastpoll.open=7F" if i == 0 else "fastpoll.open=7E") for i in range(2)], False, tmp, "open notes")
    case("filt: fallbacks=1 in the block", j, f, lambda r: sub1(r, d, r"^fastpoll[.]fallbacks=0{7}0$", "fastpoll.fallbacks=00000001"), False, tmp, "fallback")
    case("filt: opened=1 in the block", j, f, lambda r: sub1(r, d, r"^fastpoll[.]opened=0{7}2$", "fastpoll.opened=00000001"), False, tmp, "opened count")
    case("filt: the block before the restart's query stop", j, f, lambda r: wr(r, d, _move_block_first(rd(r, d))), False, tmp, "lifecycle")
    case("filt: the block twice", j, f, lambda r: wr(r, d, _dup_block(rd(r, d))), False, tmp, "lifecycle")
    case("filt: the debug log deleted", j, f, lambda r: rm(r, d), False, tmp, "lifecycle")
    case("filt: after the restart one rdcuhdu row twice (unrelated instance)", j, f,
         lambda r: wr(r, "floppy1/TREE5.TXT", _dup_tree_row(rd(r, "floppy1/TREE5.TXT"))), False, tmp, "after the restart the tree")
    case("filt: HardwareIds with an extra punctuated ID", j, f,
         lambda r: set_hw(r, ids_raw(["USB" + BS + "VID_0627&PID_0001)", "USB" + BS + "VID_0627&PID_0001"])), False, tmp, "HardwareIds")
    case("filt: HardwareIds of another product", j, f, lambda r: set_hw(r, ids_raw(["USB" + BS + "VID_0627&PID_0002"])), False, tmp, "HardwareIds")
    case("filt: HardwareIds value removed (AddReg keys still name the ID)", j, f, lambda r: _rm_hw(r), False, tmp, "HardwareIds")
    case("filt: HardwareIds with a second ID", j, f, lambda r: set_hw(r, ids_raw(["USB" + BS + "VID_0627&PID_0001", "USB" + BS + "VID_0627&PID_0003"])), False, tmp, "HardwareIds")
    case("filt: HardwareIds without its NUL terminators", j, f, lambda r: set_hw(r, b"USB" + BS.encode() + b"VID_0627&PID_0001"), False, tmp, "HardwareIds")
    case("filt: HardwareIds without the list's own terminator (one NUL only)", j, f, lambda r: set_hw(r, ids_raw(["USB" + BS + "VID_0627&PID_0001"], term=False)), False, tmp, "HardwareIds")
    case("filt: HardwareIds assigned twice (a valid one, then a wrong one)", j, f, lambda r: _hw_twice(r), False, tmp, "HardwareIds")
    case("filt: HardwareIds continuation inside a byte token", j, f, lambda r: _hw_split_token(r), False, tmp, "HardwareIds")
    case("filt: HardwareIds with a malformed token", j, f, lambda r: _bad_token(r), False, tmp, "HardwareIds")
    case("filt: the restart's start line names another driver (rdcuehci)", j, f,
         lambda r: wr(r, d, _rename_last_start(rd(r, d))), False, tmp, "lifecycle")
    case("filt: the HID children belong to another hub node", j, f, lambda r: wr(r, d, re.sub(r"^(host: node [0-9]+ child of )1(: USB.VID_0627)", lambda m: m.group(1) + "7" + m.group(2), rd(r, d), flags=re.M)), False, tmp, "root hub")
    case("filt: the HID children ID changed to USBxVID_0627&PID_0001", j, f, lambda r: wr(r, d, re.sub(r"^(host: node [0-9]+ child of 1: USB).(VID_0627&PID_0001)", lambda m: m.group(1) + "x" + m.group(2), rd(r, d), flags=re.M)), False, tmp, "root hub")
    case("filt: one open note before its own node's AddDevice", j, f, lambda r: wr(r, d, _late_adddevice(rd(r, d))), False, tmp, "each open note comes after")
    case("filt: restart exit code 1", j, f, lambda r: wr(r, "floppy1/RESTARTX.TXT", "1" + chr(13) + NL), False, tmp, "restart 0 exit 0")
    case("filt: HOSTCTL restart printed a failed status", j, f, lambda r: wr(r, "floppy1/RESTART.TXT", "restart 0: status c0000001" + chr(13) + NL), False, tmp, "printed its status line")
    # the restart's lifecycle: every node 0 state line counts, a failed stop is no stop, one counter block in the capture
    life = "fast poll: the capture holds the restart's lifecycle"
    case("filt: a node 0 shutdown between the stop and the start", j, f,
         lambda r: sub1(r, d, r"^(host: node 0 stop -> 0)$", "host: node 0 stop -> 0" + NL + "host: node 0 shutdown power -> 0"), False, tmp, life)
    case("filt: a failed qualified start (function rdcuxhci start device) after the stop", j, f,
         lambda r: sub1(r, d, r"^(host: node 0 stop -> 0)$", "host: node 0 stop -> 0" + NL + "host: node 0 function rdcuxhci start device -> c0000001"), False, tmp, life)
    case("filt: 'stop failed -> 0' instead of the stop", j, f, lambda r: sub1(r, d, r"^host: node 0 stop -> 0$", "host: node 0 stop failed -> 0"), False, tmp, life)
    case("filt: a second, partial counter block contradicting the first", j, f,
         lambda r: sub1(r, d, r"^(host: node 0 stop -> 0)$", "fastpoll.mode=00000004" + NL + "fastpoll.opened=00000001" + NL + "host: node 0 stop -> 0"), False, tmp, life)
    # slots: the slot read at each open note, the endpoint and the intervals of the notes, the mode of the block
    case("filt: both slot assignments moved after the open notes", j, f, lambda r: wr(r, d, _slots_after_opens(rd(r, d))), False, tmp,
         "fast poll: each open note comes after the successful filter AddDevice")
    case("filt: both ports enumerated with the same slot", j, f, lambda r: sub1(r, d, r"^enum[.]port[.]slot=02010002$", "enum.port.slot=02010001"), False, tmp,
         "fast poll: those ports are enumerated with distinct slots")
    notes = "fast poll: both notes are interrupt endpoint 03"
    case("filt: one open note on endpoint 02", j, f, lambda r: sub1(r, d, r"^fastpoll[.]open=0203", "fastpoll.open=0202"), False, tmp, notes)
    case("filt: one open note's programmed interval 00 (mode 2 offers 01)", j, f, lambda r: sub1(r, d, r"^(fastpoll[.]open=0203)0701$", "fastpoll.open=02030700"), False, tmp, notes)
    case("filt: one open note's spec interval 08 (the seed gives 07)", j, f, lambda r: sub1(r, d, r"^fastpoll[.]open=02030701$", "fastpoll.open=02030801"), False, tmp, notes)
    case("filt: one open note's spec and programmed intervals 07 and 07", j, f, lambda r: sub1(r, d, r"^fastpoll[.]open=02030701$", "fastpoll.open=02030707"), False, tmp, notes)
    case("filt: the block's mode 3 (mode 2 asked)", j, f, lambda r: sub1(r, d, r"^fastpoll[.]mode=00000002$", "fastpoll.mode=00000003"), False, tmp, "fast poll: that block holds fastpoll.mode=2")
    # the INF's seed in the hosted key against the documented seed of the run
    case("filt: the hosted Driver key's bInterval is 2 (the run was seeded 16)", j, f, lambda r: sub1(r, "floppy1/RFILT.TXT", r'^"bInterval"=dword:00000010', '"bInterval"=dword:00000002'), False, tmp, "filter: the hosted key's Driver bInterval is 16")
    case("filt: the hosted Driver key's bInterval assigned twice", j, f,
         lambda r: sub1(r, "floppy1/RFILT.TXT", r'^"bInterval"=dword:00000010', '"bInterval"=dword:00000010' + NL + '"bInterval"=dword:00000002'), False, tmp, "filter: the hosted key's Driver bInterval is 16")
    # the registry export: every section of a key is read
    hk = "HKEY_LOCAL_MACHINE" + BS + "SYSTEM" + BS + "CurrentControlSet" + BS + "Services" + BS + "WDMHOST" + BS + "Drivers" + BS + "hidusbf"
    case("filt: a second section of the key with another HardwareIds value", j, f,
         lambda r: wr(r, "floppy1/RFILT.TXT", rd(r, "floppy1/RFILT.TXT") + "[" + hk + "]" + NL + '"HardwareIds"=hex(7):' + hw_text(ids_raw(["USB" + BS + "VID_0627&PID_0009"])) + NL), False, tmp,
         "filter: the hosted key's HardwareIds is exactly")
    case("filt: LowerFilters names another filter (hidusbx)", j, f, lambda r: sub1(r, "floppy1/RFILT.TXT", r'^"LowerFilters"=hex\(7\):68,69,64,75,73,62,66,', '"LowerFilters"=hex(7):68,69,64,75,73,62,78,'), False, tmp, "filter: the hosted key's LowerFilters is exactly")
    case("filt: HOSTCTL install exit code 1", j, f, lambda r: wr(r, "floppy1/FINSTX.TXT", "1" + chr(13) + NL), False, tmp, "filter: HOSTCTL install hidusbf exit 0")
    case("filt: the driver directory listing without a row (a name in a text only)", j, f, lambda r: wr(r, "floppy1/FDIR.TXT", "hidusbf.sys" + NL), False, tmp, "filter: hidusbf.sys is in System32")
    case("filt: the driver directory listing is a listing of another folder", j, f, lambda r: sub1(r, "floppy1/FDIR.TXT", r"^ Directory of C:\\WINNT\\system32\\drivers", " Directory of C:\\WINNT"), False, tmp, "filter: hidusbf.sys is in System32")
    case("filt: hidusbf's DriverEntry lines removed from the host's log and the capture", j, f,
         lambda r: [wr(r, rel, re.sub(r"^host: hidusbf DriverEntry -> 0\n", "", rd(r, rel), flags=re.M)) for rel in ("floppy1/HLOG.TXT", d)], False, tmp, "filter: the host loaded hidusbf")
    case("filt: hidusbf's DriverEntry answered c0000001", j, f,
         lambda r: [wr(r, rel, rd(r, rel).replace("host: hidusbf DriverEntry -> 0", "host: hidusbf DriverEntry -> c0000001")) for rel in ("floppy1/HLOG.TXT", d)], False, tmp, "filter: the host loaded hidusbf")
    case("filt: after the restart other instances in the tree (before it the capture's)", j, f, lambda r: subn(r, "floppy1/TREE5.TXT", r"\[[0-9]+-", "[99999-"), False, tmp, "fast poll: after the restart the tree shows two started rdcuhdu rows")
    case("filt: the tree before the restart shows another instance", j, f, lambda r: sub1(r, "floppy1/TREE.TXT", r"\[68284-", "[68285-"), False, tmp, "fast poll: after the restart the tree shows two started rdcuhdu rows")
    case("filt: after the restart two rows on node 4 and node 04", j, f, lambda r: sub1(r, "floppy1/TREE5.TXT", r"^(\s*)5( started rdcuhdu)", "    04 started rdcuhdu"), False, tmp, "fast poll: after the restart the tree shows two started rdcuhdu rows")
    # the two opens on one HID node at the time of the notes, the tree's exit code, node numbers before the restart
    case("filt: both opens resolve to one HID node (a port reassigned, restored before the stop)", j, f, lambda r: wr(r, d, _same_port_reassign(rd(r, d))), False, tmp,
         "fast poll: the two opens resolve to the two distinct HID nodes")
    case("filt: HOSTCTL tree after the restart exit code 1", j, f, lambda r: wr(r, "floppy1/TREE5X.TXT", "1" + chr(13) + NL), False, tmp, "fast poll: HOSTCTL tree after the restart exit 0")
    case("filt: HOSTCTL tree after the restart exit code file missing", j, f, lambda r: rm(r, "floppy1/TREE5X.TXT"), False, tmp, "fast poll: HOSTCTL tree after the restart exit 0")
    case("filt: no successful start device before the query stop (the first start removed)", j, f,
         lambda r: sub1(r, d, r"^host: node 0 rdcuxhci start device -> 0\n", ""), False, tmp, life)
    case("filt: a failed qualified start as the only start before the query stop", j, f,
         lambda r: sub1(r, d, r"^host: node 0 rdcuxhci start device -> 0$", "host: node 0 function rdcuxhci start device -> c0000001"), False, tmp, life)
    case("filt: the two HID rows before the restart on node 2 and node 02", j, f, lambda r: sub1(r, "floppy1/TREE.TXT", r"^(\s*)3( started rdcuhdu)", "   02 started rdcuhdu"), False, tmp,
         "fast poll: after the restart the tree shows two started rdcuhdu rows")
    # the other fast modes' own runs: baselines, one change in each, and a run judged as the wrong mode
    for mode, run, seed, nm, hexn in ((3, a.fpf3, "16", "fpf3", "fastpoll.open=0203070"), (4, a.fpf4, "128", "fpf4", "fastpoll.open=02030A0")):
        if not run:
            continue
        Nm = load("inst_ntfilt", {"RDCU_FILT_FAST": str(mode), "RDCU_FILT_BINT": seed})
        jm = Nm.filt_checks
        case("%s: the run as retained" % nm, jm, run, None, True, tmp)
        notes_m = "fast poll: both notes are interrupt endpoint 03"
        first = [m for m in re.finditer(r"^fastpoll[.]open=([0-9A-F]{8})$", rd(run, d), re.M)][0].group(1)
        sp, pg = first[4:6], first[6:8]
        case("%s: one open note's programmed interval changed" % nm, jm, run, lambda r: sub1(r, d, r"^fastpoll[.]open=" + first[:6] + pg + "$", "fastpoll.open=" + first[:6] + ("01" if pg != "01" else "02")), False, tmp, notes_m)
        case("%s: one open note's spec interval changed" % nm, jm, run, lambda r: sub1(r, d, r"^fastpoll[.]open=" + first[:4] + sp + pg + "$", "fastpoll.open=" + first[:4] + ("08" if sp != "08" else "09") + pg), False, tmp, notes_m)
        case("%s: one open note on endpoint 04" % nm, jm, run, lambda r: sub1(r, d, r"^fastpoll[.]open=" + first[:2] + "03", "fastpoll.open=" + first[:2] + "04"), False, tmp, notes_m)
        case("%s: the block's mode 2" % nm, jm, run, lambda r: sub1(r, d, r"^fastpoll[.]mode=0000000%d$" % mode, "fastpoll.mode=00000002"), False, tmp, "fast poll: that block holds fastpoll.mode=%d" % mode)
        Nw = load("inst_ntfilt", {"RDCU_FILT_FAST": "2", "RDCU_FILT_BINT": seed})
        case("%s: the run judged as mode 2" % nm, Nw.filt_checks, run, None, False, tmp, "fast poll: that block holds fastpoll.mode=2")
        case("%s: the run judged as mode 2 (the notes' intervals)" % nm, Nw.filt_checks, run, None, False, tmp, notes_m)


def run_plain(a, tmp):
    """The filter run without a fast mode (RDCU_FILT_FAST unset)."""
    N = load("inst_ntfilt", {})
    j = N.filt_checks
    case("plain filt: the run as retained", j, a.plain, None, True, tmp)

    def no_add(r):
        for rel in ("floppy1/HLOG.TXT", "debugcon1.log"):
            if os.path.exists(os.path.join(r, rel)):
                wr(r, rel, re.sub(r"^host: node [0-9]+ lower filter hidusbf AddDevice -> 0\n", "", rd(r, rel), flags=re.M))
    case("plain filt: both filter AddDevice lines removed from the host's log and the capture", j, a.plain, no_add, False, tmp, "AddDevice")
    case("plain filt: HardwareIds with an extra punctuated ID", j, a.plain, lambda r: set_hw(r, ids_raw(["USB" + BS + "VID_0627&PID_0001)", "USB" + BS + "VID_0627&PID_0001"])), False, tmp, "HardwareIds")
    case("plain filt: one tree row twice", j, a.plain, lambda r: wr(r, "floppy1/TREE.TXT", _dup_tree_row(rd(r, "floppy1/TREE.TXT"))), False, tmp, "filter: both HID nodes")


def _slots_after_opens(t):
    """The enum.port.slot lines before the restart's query stop moved to just before it (after every open note)."""
    k = t.index("host: node 0 query stop -> 0")
    head, tail = t[:k], t[k:]
    lines = re.findall(r"^enum[.]port[.]slot=[0-9A-F]{8}\n", head, re.M)
    if len(lines) < 2:
        raise RuntimeError("no slot assignments to move")
    for x in lines:
        head = head.replace(x, "", 1)
    return head + "".join(lines) + tail


def _rename_last_start(t):
    """The first 'node 0 rdcuxhci start device -> 0' line after the query stop becomes an rdcuehci line."""
    k = t.index("host: node 0 query stop -> 0")
    m = re.compile(r"^host: node 0 rdcuxhci start device -> 0$", re.M).search(t, k)
    return t[:m.start()] + "host: node 0 rdcuehci start device -> 0" + t[m.end():]


def _late_adddevice(t):
    """Move the filter AddDevice line of the node whose open note is the later one to just before the query stop."""
    notes = list(re.finditer(r"^fastpoll[.]open=([0-9A-F]{2})[0-9A-F]{6}$", t, re.M))
    slot = notes[1].group(1)
    port = [m for m in re.finditer(r"^enum[.]port[.]slot=([0-9A-F]{2})[0-9A-F]{2}00" + slot + "$", t, re.M)][0].group(1)
    node = re.search(r"^host: node ([0-9]+) child of 1: [^\n]*instance [^\n ]*-" + str(int(port, 16)) + " -> rdcuhdu$", t, re.M).group(1)
    line = "host: node %s lower filter hidusbf AddDevice -> 0" % node
    t = t.replace(line + NL, "", 1)
    k = t.index("host: node 0 query stop -> 0")
    return t[:k] + line + NL + t[k:]


def _rm_hw(r):
    t = rd(r, "floppy1/RFILT.TXT")
    lines = t.split(NL)
    i = [k for k, l in enumerate(lines) if l.startswith('"HardwareIds"=hex(7):')][0]
    j = i
    while lines[j].endswith(BS):
        j += 1
    del lines[i:j + 1]
    wr(r, "floppy1/RFILT.TXT", NL.join(lines))


def _bad_token(r):
    set_hw(r, ids_raw(["USB" + BS + "VID_0627&PID_0001"]))
    sub1(r, "floppy1/RFILT.TXT", r'^"HardwareIds"=hex\(7\):55,', '"HardwareIds"=hex(7):5,')


def _hw_twice(r):
    set_hw(r, ids_raw(["USB" + BS + "VID_0627&PID_0001"]))
    t = rd(r, "floppy1/RFILT.TXT")
    t = t.replace('"HardwareIds"=hex(7):', '"HardwareIds"=hex(7):' + hw_text(ids_raw(["USB" + BS + "VID_0627&PID_0009"])) + NL + '"HardwareIds"=hex(7):', 1)
    wr(r, "floppy1/RFILT.TXT", t)


def _hw_split_token(r):
    set_hw(r, ids_raw(["USB" + BS + "VID_0627&PID_0001"]))
    t = rd(r, "floppy1/RFILT.TXT")
    t = t.replace('"HardwareIds"=hex(7):55,', '"HardwareIds"=hex(7):5' + BS + NL + '  5,', 1)
    wr(r, "floppy1/RFILT.TXT", t)


def _dup_tree_row(t):
    rows = [l for l in t.split(NL) if " started rdcuhdu " in l]
    keep = [l for l in t.split(NL) if " started rdcuhdu " not in l]
    return NL.join(keep + [rows[0], rows[0]])


_BLOCK = r"^fastpoll[.]mode=[0-9A-F]{8}\nfastpoll[.]opened=[0-9A-F]{8}\nfastpoll[.]fallbacks=[0-9A-F]{8}\n"


def _block(t):
    m = re.search(_BLOCK, t, re.M)
    if m is None:
        raise RuntimeError("no block")
    return m


def _move_block_first(t):
    m = _block(t)
    return m.group(0) + t[:m.start()] + t[m.end():]


def _dup_block(t):
    m = _block(t)
    return t[:m.end()] + m.group(0) + t[m.end():]


N_PRN = None


def run_prn(a, tmp):
    global N_PRN
    N = N_PRN = load("inst_ntprn", {})
    j = N.prn_checks
    tr = "printer-trace.jsonl"
    p = a.prn
    case("prn: the run as retained", j, p, None, True, tmp)
    case("prn: the raw trace missing from the folder", j, p, lambda r: rm(r, tr), False, tmp, "raw trace is kept")
    case("prn: the trace of another run (nonce changed in the run, trace kept)", j, p, lambda r: _renonce(r), False, tmp, "byte for byte")
    case("prn: the tool printed another nonce", j, p, lambda r: sub1(r, "floppy1/PRNJ.TXT", r"^PRN nonce [0-9a-f]{16}", "PRN nonce 0000000000000000"), False, tmp, "nonce")
    case("prn: no nonce file", j, p, lambda r: rm(r, "PRNNONCE.TXT"), False, tmp, "nonce")
    case("prn: one bulk OUT event dropped", j, p, lambda r: _drop_event(r), False, tmp, "printer: byte total")
    case("prn: a bulk OUT hash altered", j, p, lambda r: _alter_hash(r), False, tmp, "byte for byte")
    case("prn: the trace emptied", j, p, lambda r: wr(r, tr, ""), False, tmp, "raw trace is kept")
    case("prn: a truncated row after the good events", j, p, lambda r: wr(r, tr, rd(r, tr) + '{"time": 1, "event": "bulk_out", "len'), False, tmp, "raw trace is kept")
    case("prn: a bulk OUT row with a string length", j, p, lambda r: _string_length(r), False, tmp, "printer: byte total")
    case("prn: EndPagePrinter line removed", j, p, lambda r: sub1(r, "floppy1/PRNJ.TXT", r"^PRN EndPagePrinter: ok\n", ""), False, tmp, "printer: the job:")
    case("prn: OpenPrinter and StartPagePrinter lines removed", j, p,
         lambda r: [sub1(r, "floppy1/PRNJ.TXT", x, "") for x in (r"^PRN OpenPrinter: ok\n", r"^PRN StartPagePrinter: ok\n")], False, tmp, "printer: the job:")
    case("prn: the summary line moved to the top of the job file", j, p, lambda r: _end_first(r), False, tmp, "printer: the job:")
    case("prn: the job's success lines shuffled", j, p, lambda r: _shuffle_job(r), False, tmp, "printer: the job:")
    case("prn: a row with a repeated event key hides a bulk OUT", j, p, lambda r: _dup_key_row(r), False, tmp, "raw trace is kept")
    case("prn: a row with NaN", j, p, lambda r: wr(r, tr, rd(r, tr) + '{"time": NaN, "event": "reset"}' + NL), False, tmp, "raw trace is kept")
    case("prn: the port step's file holds only the summary line", j, p, lambda r: wr(r, "floppy1/PRNP.TXT", "PRN END failures 0" + NL), False, tmp, "the port value written")
    case("prn: the printer driver step's file holds only the summary line", j, p, lambda r: wr(r, "floppy1/PRNA.TXT", "PRN END failures 0" + NL), False, tmp, "the printer driver added")
    case("prn: the port list lacks the known-port line", j, p, lambda r: sub1(r, "floppy1/PRNL.TXT", r"^PRN port .*known to the spooler: ok\n", ""), False, tmp, "the spooler knows the port")
    job = "printer: the job:"
    case("prn: the spooler stop's output missing", j, p, lambda r: rm(r, "floppy1/NSTOP.TXT"), False, tmp, "printer: NSTOP.TXT holds")
    case("prn: the spooler start's output missing", j, p, lambda r: rm(r, "floppy1/NSTART.TXT"), False, tmp, "printer: NSTART.TXT holds")
    case("prn: the spooler could not be started", j, p, lambda r: wr(r, "floppy1/NSTART.TXT", "The Spooler service could not be started." + NL), False, tmp, "printer: NSTART.TXT holds")
    case("prn: an extra EndDocPrinter line before the job started", j, p,
         lambda r: sub1(r, "floppy1/PRNJ.TXT", r"^(PRN driver chosen[^\n]*)$", "PRN EndDocPrinter: ok" + NL + "PRN driver chosen: Generic / Text Only"), False, tmp, job)
    case("prn: an extra OpenPrinter line in the job", j, p, lambda r: sub1(r, "floppy1/PRNJ.TXT", r"^(PRN OpenPrinter: ok)$", "PRN OpenPrinter: ok" + NL + "PRN OpenPrinter: ok"), False, tmp, job)
    case("prn: the job names another driver", j, p, lambda r: sub1(r, "floppy1/PRNJ.TXT", r"^PRN driver chosen: Generic / Text Only$", "PRN driver chosen: Other driver"), False, tmp, job)
    case("prn: GetPrinter reports the port LPT1:", j, p, lambda r: sub1(r, "floppy1/PRNJ.TXT", r"^(PRN printer status 00000000 jobs 0 port ).*$", "PRN printer status 00000000 jobs 0 port LPT1:"), False, tmp, job)
    case("prn: the printer status line missing", j, p, lambda r: sub1(r, "floppy1/PRNJ.TXT", r"^PRN printer status [^\n]*\n", ""), False, tmp, job)
    case("prn: AddPrinter line missing (the printer was there already)", j, p, lambda r: sub1(r, "floppy1/PRNJ.TXT", r"^PRN AddPrinter on [^\n]*\n", ""), False, tmp, job)
    case("prn: an unknown line in the port list file", j, p, lambda r: sub1(r, "floppy1/PRNL.TXT", r"^(PRN port count [0-9]+)$", "PRN port count 9" + NL + "PRN something else: ok"), False, tmp, "printer: the spooler knows the port")
    case("prn: the spooler stop's output says it is starting", j, p, lambda r: wr(r, "floppy1/NSTOP.TXT", "The Spooler service is starting." + NL + "The Spooler service was stopped successfully." + NL), False, tmp, "printer: NSTOP.TXT holds")
    case("prn: the spooler start's success line twice", j, p, lambda r: wr(r, "floppy1/NSTART.TXT", rd(r, "floppy1/NSTART.TXT") + "The Spooler service was started successfully." + NL), False, tmp, "printer: NSTART.TXT holds")
    case("prn: the driver line repeated in the port list file", j, p, lambda r: sub1(r, "floppy1/PRNL.TXT", r"^(PRN driver: Generic / Text Only)$", "PRN driver: Generic / Text Only" + NL + "PRN driver: Generic / Text Only"), False, tmp, "printer: the spooler knows the port")
    case("prn: the host's tree without rdcuprn", j, p, lambda r: wr(r, "floppy1/TREE.TXT", "".join(x + NL for x in rd(r, "floppy1/TREE.TXT").split(NL) if " rdcuprn " not in x)), False, tmp, "printer: the host's tree shows rdcuprn started")
    # a job of two events: the slices in order pass; the same events swapped, or one of them alone, do not
    case("prn: the one event split in two, the slices in order (positive case)", j, p, lambda r: _split_events(r, False, False), True, tmp)
    case("prn: the one event split in two, the events swapped", j, p, lambda r: _split_events(r, True, False), False, tmp, "printer: the bulk OUT events in order are the job's bytes")
    case("prn: the one event split in two, the second dropped", j, p, lambda r: _split_events(r, False, True), False, tmp, "printer: byte total")
    # the lists must hold entries and keep the tool's order; the job's record lines stand between the end of the document and the empty-queue line only
    listed = "printer: the spooler listed ports and drivers"
    case("prn: no ports listed (count 0, the known-port line kept)", j, p,
         lambda r: wr(r, "floppy1/PRNL.TXT", re.sub(r"^PRN port: [^\n]*\n", "", rd(r, "floppy1/PRNL.TXT"), flags=re.M).replace("PRN port count 9", "PRN port count 0")), False, tmp, listed)
    case("prn: no drivers listed (count 0)", j, p,
         lambda r: wr(r, "floppy1/PRNL.TXT", re.sub(r"^PRN driver: [^\n]*\n", "", rd(r, "floppy1/PRNL.TXT"), flags=re.M).replace("PRN driver count 1", "PRN driver count 0")), False, tmp, listed)
    case("prn: the driver count says 2 with one driver line", j, p, lambda r: sub1(r, "floppy1/PRNL.TXT", r"^PRN driver count 1$", "PRN driver count 2"), False, tmp, "printer: the spooler knows the port")
    case("prn: the driver line before the port count", j, p,
         lambda r: wr(r, "floppy1/PRNL.TXT", rd(r, "floppy1/PRNL.TXT").replace("PRN driver: Generic / Text Only" + NL, "").replace("PRN port: LPT1:", "PRN driver: Generic / Text Only" + NL + "PRN port: LPT1:")), False, tmp, "printer: the spooler knows the port")
    case("prn: a job record line before StartDocPrinter", j, p,
         lambda r: sub1(r, "floppy1/PRNJ.TXT", r"^(PRN StartDocPrinter: ok)$", "PRN job 1 status 00000000 pages 0" + NL + "PRN StartDocPrinter: ok"), False, tmp, job)
    case("prn: a job record line after the printer status line", j, p,
         lambda r: sub1(r, "floppy1/PRNJ.TXT", r"^(PRN GetPrinter reports no job: ok)$", "PRN job 1 status 00000000 pages 0" + NL + "PRN GetPrinter reports no job: ok"), False, tmp, job)
    case("prn: the queue's driver is another one in the printer status line", j, p, lambda r: sub1(r, "floppy1/PRNJ.TXT", r"driver Generic / Text Only\s*$", "driver Other driver"), False, tmp, job)
    case("prn: the printer status line carries no driver", j, p, lambda r: sub1(r, "floppy1/PRNJ.TXT", r" driver Generic / Text Only\s*$", ""), False, tmp, job)


def _same_port_reassign(t):
    """The keyboard's open note preceded by an assignment of its slot to the mouse's port (so that both opens resolve to the
    mouse's node), the two true assignments restored just before the restart's query stop."""
    m = re.search(r"^fastpoll[.]open=01", t, re.M)
    q = re.search(r"^host: node 0 query stop -> 0$", t, re.M)
    if m is None or q is None:
        raise RuntimeError("mutation did not apply: no keyboard open note or no query stop")
    return t[:m.start()] + "enum.port.slot=02010001" + NL + t[m.start():q.start()] + "enum.port.slot=01010001" + NL + "enum.port.slot=02010002" + NL + t[q.start():]


def _end_first(r):
    t = rd(r, "floppy1/PRNJ.TXT")
    ls = [x for x in t.split(NL) if x != ""]
    end = [x for x in ls if x.startswith("PRN END ")][0]
    wr(r, "floppy1/PRNJ.TXT", NL.join([end] + [x for x in ls if x != end]) + NL)


def _shuffle_job(r):
    t = rd(r, "floppy1/PRNJ.TXT")
    ls = [x for x in t.split(NL) if x != ""]
    i, j = ls.index("PRN StartDocPrinter: ok"), ls.index("PRN StartPagePrinter: ok")
    ls[i], ls[j] = ls[j], ls[i]
    wr(r, "floppy1/PRNJ.TXT", NL.join(ls) + NL)


def _dup_key_row(r):
    ev = rd(r, "printer-trace.jsonl").split(NL)
    k = [i for i, x in enumerate(ev) if '"bulk_out"' in x][0]
    ev[k] = '{"event": "hello", ' + ev[k][1:]
    wr(r, "printer-trace.jsonl", NL.join(ev))


def _renonce(r):
    new = "0123456789abcdef"
    wr(r, "PRNNONCE.TXT", new + NL)
    sub1(r, "floppy1/PRNJ.TXT", r"^PRN nonce [0-9a-f]{16}", "PRN nonce " + new)


def _events(r):
    return [json.loads(x) for x in rd(r, "printer-trace.jsonl").splitlines() if x.strip()]


def _put(r, ev):
    wr(r, "printer-trace.jsonl", "".join(json.dumps(e) + NL for e in ev))


def _split_events(r, swap, drop_second):
    """The first bulk OUT event replaced by two events carrying slices of the job (400 and 600 bytes) with their own SHA-256s;
    SWAP puts the second before the first, DROP_SECOND leaves only the first."""
    ev = _events(r)
    i = [k for k, e in enumerate(ev) if e.get("event") == "bulk_out"][0]
    payload = N_PRN.job_bytes(rd(r, "PRNNONCE.TXT").strip())
    parts = []
    for lo, hi in ((0, 400), (400, 1000)):
        e = dict(ev[i])
        e["length"] = hi - lo
        e["sha256"] = hashlib.sha256(payload[lo:hi]).hexdigest()
        parts.append(e)
    if swap:
        parts.reverse()
    if drop_second:
        parts = parts[:1]
    _put(r, ev[:i] + parts + ev[i + 1:])


def _drop_event(r):
    ev = _events(r)
    del ev[[i for i, e in enumerate(ev) if e.get("event") == "bulk_out"][0]]
    _put(r, ev)


def _alter_hash(r):
    ev = _events(r)
    ev[[i for i, e in enumerate(ev) if e.get("event") == "bulk_out"][0]]["sha256"] = "0" * 64
    _put(r, ev)


def _string_length(r):
    ev = _events(r)
    k = [i for i, e in enumerate(ev) if e.get("event") == "bulk_out"][0]
    if isinstance(ev[k]["length"], str):
        raise RuntimeError("the length is a string already")
    ev[k]["length"] = str(ev[k]["length"])
    _put(r, ev)


def replay(items):
    """--replay KIND=RUN ...: judge each retained run folder as it is with the judge of KIND (set2, set3, set4, dbg, filt,
    fpf2, fpf3, fpf4, prn) and print every check's verdict count; exit 1 when a judge fails any check."""
    bad_total = 0
    for it in items:
        kind, run = it.split("=", 1)
        if kind.startswith("set"):
            N = load("inst_ntset", {"RDCU_SET_NAME": "RdcUsbFastPollFsLs", "RDCU_SET_NUM": kind[3:], "RDCU_SET_MOUSE": "1", "RDCU_SET_DBGVIEW": "1", "RDCU_SET_SNAP": "1"})
            checks = N.checks("j1", run)[0]
        elif kind == "dbg":
            N = load("inst_ntset", {"RDCU_SET_NAME": "RdcUsbLogDebugView", "RDCU_SET_NUM": "1"})
            checks = N.checks("j1", run)[0]
        elif kind in ("filt", "fpf2", "fpf3", "fpf4"):
            env = {} if kind == "filt" else {"RDCU_FILT_FAST": kind[3:], "RDCU_FILT_BINT": "128" if kind == "fpf4" else "16"}
            N = load("inst_ntfilt", env)
            checks = N.filt_checks(run)
        elif kind == "prn":
            N = load("inst_ntprn", {})
            checks = N.prn_checks(run)
        else:
            raise SystemExit("unknown kind " + kind)
        bad = [w for w, p in checks if not p]
        bad_total += len(bad)
        print("%-6s %-60s %d of %d checks pass%s" % (kind, os.path.basename(run.rstrip("/")), len(checks) - len(bad), len(checks),
                                                    "" if not bad else "; failed: " + "; ".join(b[:90] for b in bad)))
    return 1 if bad_total else 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--replay", nargs="+", metavar="KIND=RUN")
    ap.add_argument("--set")
    ap.add_argument("--dbg")
    ap.add_argument("--filt")
    ap.add_argument("--plain")
    ap.add_argument("--fpf3")
    ap.add_argument("--fpf4")
    ap.add_argument("--prn")
    ap.add_argument("--set-num", type=int, default=2)
    ap.add_argument("--filt-fast", type=int, default=2)
    ap.add_argument("--filt-bint", default="16")
    a = ap.parse_args()
    if a.replay:
        return replay(a.replay)
    if not any((a.set, a.dbg, a.filt, a.plain, a.prn)):
        print(__doc__)
        return 2
    tmp = tempfile.mkdtemp(prefix="ntjudge-")
    try:
        for opt, fn in ((a.set, run_set), (a.dbg, run_dbg), (a.filt, run_filt), (a.plain, run_plain), (a.prn, run_prn)):
            if opt:
                fn(a, tmp)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    print("%d case(s) not as expected: %s" % (len(failures), "; ".join(failures)) if failures else "all cases as expected")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
