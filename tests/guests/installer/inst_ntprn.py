"""Task 19.1-R: a printer spooler job on NT 4.0 under rdc-winwdm (parity row 56, the part record 0077 section 2.4 leaves owed).

The installer leg of inst_ntw.py (NT 4.0 j1) with a simulated USB printer (class 07/01/02, a test device
of rdc-usb-function-drivers' tests/guests/printer/model.py, served over usb-redir by a process the queue's wrapper
(leg.ps1) starts; this rig connects QEMU to it and reads its trace is RDCU_PRN_TRACE, kept as printer-trace.jsonl in the run folder, its port RDCU_PRN_PORT) beside the keyboard:

  python inst_ntprn.py inst_ntw.py leg j1 [inst_ntw.py's own arguments]

The package install brings the printer class driver (rdcuprn.sys, with its monitor rdcuprmn.dll on the
older systems) hosted by rdc-winwdm. After the leg's host start and tree the guest runs PRNJOB.EXE
(prnjob.c, built by build_prnjob.cmd): it adds the port \\\\.\\USBPRN1 to the local port list, the spooler is
restarted, then PRNJOB lists ports and drivers, adds a printer on that port with a RAW print processor,
and spools one RAW job of 1000 bytes and waits for the spooler to finish it. Judged, from the text the
guest wrote and the device model's trace: every PRNJOB step ok, the host's tree shows rdcuprn started,
and the model received exactly 1000 bytes on its bulk OUT endpoint (the sum of its bulk_out events, each
event's SHA-256 matching the same slice of the job's bytes, in order). Nothing is read by eye. Not read here: printed
output (the model is no printer language engine), unplug or sleep during a job.
"""
import hashlib
import json
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "winwdm-usbd"))
sys.path.insert(0, os.path.join(HERE, "..", "nt"))
sys.path.insert(0, os.path.join(HERE, "..", "winwdm"))
import inst_ntw as N  # noqa: E402

PRNJOB = os.environ.get("RDCU_PRNJOB", "")
JOBLEN = 1000
BS = chr(92)


NONCE = os.urandom(8).hex()   # this run's nonce: in the job's first bytes (prnjob.c) and in the run folder's PRNNONCE.TXT
TRACE_KEPT = "printer-trace.jsonl"   # the device model's raw trace, kept in the run folder (the judge reads this copy)


def job_bytes(nonce):
    """The job's bytes: the pattern with "RDCU-" + the run's nonce + "-" over the first 22 (as prnjob.c writes it)."""
    b = bytearray((10 if i % 50 == 49 else 65 + i % 26) for i in range(JOBLEN))
    b[0:22] = ("RDCU-%s-" % nonce).encode("ascii")
    return bytes(b)


_orig_media = N.media
_orig_run_cmd = N.run_cmd
_orig_checks = N.checks
_orig_qemu_args = N.qemu_args


def qemu_args(leg, disk, fl, medium, run, start):
    args = _orig_qemu_args(leg, disk, fl, medium, run, start)
    if start != 1:
        return args
    port = os.environ.get("RDCU_PRN_PORT", "")
    if not port:
        raise SystemExit("RDCU_PRN_PORT (the printer model's listening port) is not set")
    # the leg's controller id is xh; ports 1 keyboard, 2 the printer
    return args + ["-chardev", "socket,id=red0,host=127.0.0.1,port=%s" % port,
                   "-device", "usb-redir,id=dev1,bus=xh.0,port=2,chardev=red0"]


def media(a, leg, run):
    m, hashes = _orig_media(a, leg, run)
    with open(os.path.join(run, "PRNNONCE.TXT"), "w") as f:
        f.write(NONCE + "\n")
    if not os.path.isfile(PRNJOB):
        raise SystemExit("RDCU_PRNJOB %r is not a file" % PRNJOB)
    d = os.path.join(m, "PRN")
    os.makedirs(d)
    shutil.copyfile(PRNJOB, os.path.join(d, "PRNJOB.EXE"))
    hashes["PRNJOB.EXE (guest tool, prnjob.c)"] = N.sha256(PRNJOB)
    # the base image has no printer driver: the four files of NT 4.0's "Generic / Text Only" (its own media's RASDD.DLL,
    # RASDDUI.DLL, RASDDUI.HLP and TXTONLY.DLL, extracted from their cabinets; test media, never tracked), RDCU_PRNDRV
    drv = os.environ.get("RDCU_PRNDRV", "")
    for n in ("RASDD.DLL", "RASDDUI.DLL", "RASDDUI.HLP", "TXTONLY.DLL"):
        f = os.path.join(drv, n)
        if not os.path.isfile(f):
            raise SystemExit("RDCU_PRNDRV %r lacks %s" % (drv, n))
        os.makedirs(os.path.join(d, "DRV"), exist_ok=True)
        shutil.copyfile(f, os.path.join(d, "DRV", n))
        hashes["printer driver file " + n + " (NT 4.0 media)"] = N.sha256(f)
    return m, hashes


def run_cmd(leg, start):
    text = _orig_run_cmd(leg, start)
    if start != 1:
        return text
    anchor = None
    for line in text.split("\n"):
        if line.endswith("log > a:\\HLOG.TXT"):
            anchor = line
    if anchor is None:
        raise ValueError("the leg's RUN.CMD has no HLOG line to put the spooler job after")
    tool = "%M%\\PRN\\PRNJOB.EXE"
    mine = [anchor,
            "%s port > a:\\PRNP.TXT 2>&1" % tool,
            "net stop spooler > a:\\NSTOP.TXT 2>&1",
            "net start spooler > a:\\NSTART.TXT 2>&1",
            # where the printer driver files are on this system (the spooler's driver list was empty)
            "dir C:\\ /a > a:\\DIRC.TXT 2>&1",
            "dir /s /b C:\\*TTY.* C:\\*RASDD*.* C:\\*UNIDRV*.* C:\\*NTPRINT.* > a:\\DRVF.TXT 2>&1",
            "dir /s /b %SystemRoot%\\system32\\spool > a:\\SPL.TXT 2>&1",
            "copy %M%\\PRN\\DRV\\*.* %SystemRoot%\\system32\\spool\\drivers\\w32x86\\ > a:\\DRVCP.TXT 2>&1",
            "%s adddrv > a:\\PRNA.TXT 2>&1" % tool,
            "%s list > a:\\PRNL.TXT 2>&1" % tool,
            "%s job %s > a:\\PRNJ.TXT 2>&1" % (tool, NONCE),
            "%s log > a:\\HLOG2.TXT" % N.HOSTCTL]
    return text.replace(anchor, "\n".join(mine))


def _read(run, sub, name):
    p = os.path.join(run, sub, name)
    if not os.path.isfile(p):
        return None
    raw = open(p, "rb").read()
    if raw[:2] in (b"\xff\xfe", b"\xfe\xff"):
        return raw.decode("utf-16").replace("\r\n", "\n")
    return raw.decode("latin-1").replace("\r\n", "\n")


def _no_dups(pairs):
    d = dict(pairs)
    if len(d) != len(pairs):
        raise ValueError("repeated key")
    return d


def _no_const(x):
    raise ValueError("not JSON: " + x)


def trace_events(path):
    """The events of a JSON-lines trace and the number of non-blank rows that are not a JSON object (a malformed or
    truncated row is counted, never skipped silently)."""
    ev, bad = [], 0
    if path and os.path.isfile(path):
        for line in open(path, "r", encoding="latin-1"):
            line = line.strip()
            if line:
                try:
                    # strict: no NaN or Infinity, no repeated key in a row (a repeated "event" could hide a record)
                    e = json.loads(line, object_pairs_hook=_no_dups, parse_constant=_no_const)
                except ValueError:
                    bad += 1
                    continue
                if isinstance(e, dict):
                    ev.append(e)
                else:
                    bad += 1
    return ev, bad


def _lines(t):
    return t.split("\n")


def prn_checks(run):
    c = []
    port = BS + BS + "." + BS + "USBPRN1"
    tree = _read(run, "floppy1", "TREE.TXT") or ""
    c.append(("printer: the host's tree shows rdcuprn started",
              re.search(r"^\s*\d+ started rdcuprn ", tree, re.M) is not None))
    # the spooler's restart (the net commands' own outputs) before the job: stopped, then started, both said
    for name, want, lead in (("NSTOP.TXT", "The Spooler service was stopped successfully.", ["The Spooler service is stopping."]),
                             ("NSTART.TXT", "The Spooler service was started successfully.", ["The Spooler service is starting."])):
        ls = [x.strip() for x in _lines(_read(run, "floppy1", name) or "") if x.strip()]
        c.append(("printer: %s holds '%s' (read %s)" % (name, want, "; ".join(ls) or "no file"),
                  ls in ([want], lead + [want])))
    # each PRNJOB step's file: every line one the tool prints for that step, in the order it prints them (the exact success lines, the
    # listed filler lines between them, nothing else), no failed line, and one closing summary line last. The job's step names the
    # driver chosen and the printer's port, and its GetPrinter line reads the port back.
    nonce = (_read(run, "", "PRNNONCE.TXT") or "").strip()
    job_fill = re.compile(r"PRN job [0-9]+ status [0-9a-f]{8} pages [0-9]+")
    # the list step prints what it enumerated (port lines, then the port count, then the step line for the port, then the driver
    # lines and the driver count): the expected lines are built from the file's own port and driver lines, so that each count line
    # must equal the number of lines before it, both lists must hold at least one entry, the port must be among the ports and the
    # driver among the drivers, and the order is the tool's
    lt = _lines(_read(run, "floppy1", "PRNL.TXT") or "")
    lports = [x[len("PRN port: "):] for x in lt if x.startswith("PRN port: ")]
    ldrvs = [x[len("PRN driver: "):] for x in lt if x.startswith("PRN driver: ")]
    list_need = (["PRN port: " + x for x in lports] + ["PRN port count %d" % len(lports), "PRN port " + port + " known to the spooler: ok"] +
                 ["PRN driver: " + x for x in ldrvs] + ["PRN driver count %d" % len(ldrvs)])
    list_ok = len(lports) > 0 and port in lports and len(ldrvs) > 0 and "Generic / Text Only" in ldrvs
    c.append(("printer: the spooler listed ports and drivers (%d ports, the port %s among them; %d drivers, Generic / Text Only among them)" %
              (len(lports), port, len(ldrvs)), list_ok))
    # a job line (the wait loop's EnumJobs record) may stand only after the job was ended and before the empty-queue line
    job_need = ["PRN driver chosen: Generic / Text Only", "PRN AddPrinter on " + port + ": ok", "PRN OpenPrinter: ok",
                "PRN nonce " + nonce, "PRN StartDocPrinter: ok", "PRN StartPagePrinter: ok",
                "PRN WritePrinter 1000 bytes: ok", "PRN EndPagePrinter: ok", "PRN EndDocPrinter: ok",
                "PRN the spooler's job list is empty: ok",
                "PRN printer status 00000000 jobs 0 port " + port + " driver Generic / Text Only", "PRN GetPrinter reports no job: ok"]
    steps = (("PRNP.TXT", "the port value written", ["PRN registry port value: ok"], None, 0),
             ("PRNA.TXT", "the printer driver added", ["PRN AddPrinterDriver Generic / Text Only: ok"], None, 0),
             ("PRNL.TXT", "the spooler knows the port", list_need, None, 0),
             ("PRNJ.TXT", "the job", job_need, job_fill, job_need.index("PRN the spooler's job list is empty: ok")))
    for name, label, need, fill, window in steps:
        t = _read(run, "floppy1", name) or ""
        ls = [x for x in _lines(t) if x != ""]
        fails = re.findall(r"^PRN [^\n]*: failed [0-9]+", t, re.M)
        pos, missing, odd = 0, [], []
        for x in ls[:-1] if ls and ls[-1].startswith("PRN END ") else ls:
            if pos < len(need) and x == need[pos]:
                pos += 1
            elif fill is not None and pos == window and fill.fullmatch(x):
                continue
            else:
                odd.append(x)
        missing = need[pos:]
        closed = bool(ls) and ls[-1] == "PRN END failures 0" and sum(1 for x in ls if x.startswith("PRN END ")) == 1
        c.append(("printer: %s: PRNJOB ended with failures 0, no failed step (%s), its %d lines in order and no other line (missing: %s; unexpected: %s)" %
                  (label, "; ".join(fails) or "none", len(need), "; ".join(missing) or "none", "; ".join(odd[:2]) or "none"),
                  closed and not fails and not missing and not odd))
    t = _read(run, "floppy1", "PRNJ.TXT") or ""
    c.append(("printer: the run's nonce (%s) is the one the guest's tool printed for its job" % (nonce or "absent"),
              re.fullmatch(r"[0-9a-f]{16}", nonce) is not None and ("PRN nonce %s\n" % nonce) in t))
    kept = os.path.join(run, TRACE_KEPT)
    ev, badrows = trace_events(kept)
    c.append(("printer: the device model's raw trace is kept in the run folder (%s, %d events, %d malformed rows)" %
              (TRACE_KEPT, len(ev), badrows), len(ev) > 0 and badrows == 0))
    outs = [e for e in ev if e.get("event") == "bulk_out"]
    # every bulk OUT event carries an integer length above 0 and a 64-digit hex SHA-256
    shaped = all(isinstance(e.get("length"), int) and not isinstance(e.get("length"), bool) and e["length"] > 0 and
                 isinstance(e.get("sha256"), str) and re.fullmatch(r"[0-9a-f]{64}", e["sha256"]) is not None for e in outs)
    total = sum(e["length"] for e in outs) if shaped else -1
    c.append(("printer: byte total: the model's bulk OUT events are well formed and sum to the job's length (%d bytes in %d events; want %d; fields well formed: %s)" %
              (total, len(outs), JOBLEN, shaped), shaped and total == JOBLEN))
    # the trace carries one SHA-256 per bulk OUT event, so the concatenation of all events in order is compared with the
    # sent payload by slicing the payload at each event's length and comparing that slice's SHA-256
    payload = job_bytes(nonce)
    off, good, bad = 0, 0, []
    for k, e in enumerate(outs):
        n = e["length"] if shaped else 0
        want = hashlib.sha256(payload[off:off + n]).hexdigest()
        if n > 0 and off + n <= len(payload) and e.get("sha256") == want:
            good += 1
        else:
            bad.append(k)
        off += n
    c.append(("printer: the bulk OUT events in order are the job's bytes byte for byte (%d of %d events match their slice; %s)" %
              (good, len(outs), "bad events " + str(bad) if bad else "no mismatch"),
              shaped and len(outs) >= 1 and not bad and off == len(payload)))
    return c


def keep_trace(run):
    """The raw device trace named by RDCU_PRN_TRACE goes into the run folder at the end of the run (once); the judge
    reads only that copy, so that a judgement can be replayed from the retained folder."""
    src = os.environ.get("RDCU_PRN_TRACE", "")
    kept = os.path.join(run, TRACE_KEPT)
    if src and os.path.isfile(src) and not os.path.exists(kept):
        shutil.copyfile(src, kept)


def checks(leg, run):
    keep_trace(run)
    c, t = _orig_checks(leg, run)
    return list(c) + prn_checks(run), t


def main():
    argv = sys.argv[1:]
    if not argv or not argv[0].endswith(".py"):
        print(__doc__)
        return 2
    N.media = media
    N.run_cmd = run_cmd
    N.qemu_args = qemu_args
    N.checks = checks
    sys.argv = [os.path.join(HERE, "inst_ntw.py")] + argv[1:]
    return N.main()


if __name__ == "__main__":
    sys.exit(main())
