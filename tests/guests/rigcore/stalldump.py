"""Monitor evidence for a guest that has stopped making progress."""

from pathlib import Path
import re
import threading
import time
from uuid import uuid4

import qemuguest as q


CAPTURE_SECONDS = 30
MONITOR_ERRORS = (OSError, q.QmpError, ValueError, RuntimeError)


def remaining(deadline):
    left = deadline - time.monotonic()
    if left <= 0:
        raise TimeoutError("capture deadline exceeded")
    return left


def save_memory(command, path, size):
    """Publish only a successful, complete physical memory save."""
    path.unlink(missing_ok=True)
    pending = path.with_name(f".{path.name}.{uuid4().hex}.part")
    try:
        result = command("pmemsave", {"filename": pending.as_posix(), "val": 0, "size": size})
        if result != {} or not pending.is_file() or pending.stat().st_size != size:
            return False
        pending.replace(path)
        return True
    finally:
        pending.unlink(missing_ok=True)


def clear_pending(logs_dir, tag):
    """Remove late saves after the boot process and its capture workers exit."""
    for path in Path(logs_dir).glob(f".{tag}-*.bin.*.part"):
        path.unlink(missing_ok=True)


def dump_code(qmp_port, logs_dir, tag, registers, hmp=None, *, deadline, number=None, qmp=None):
    """Save stopped code, stack, image header, controller and memory evidence."""
    suffix = "" if number is None else f"-{number}"
    hmp = q.hmp if hmp is None else hmp
    qmp = q.qmp if qmp is None else qmp
    logs_dir = Path(logs_dir).resolve()
    out = []

    class MonitorUnavailable(Exception):
        pass

    def query(line, limit=200000):
        try:
            value = hmp(qmp_port, line, timeout=15, transaction_timeout=remaining(deadline))
        except MONITOR_ERRORS as exc:
            value = f"unavailable: {type(exc).__name__}"
        out.append(f"--- {line}\n{value[:limit]}")
        if value.lstrip().lower().startswith("unavailable"):
            raise MonitorUnavailable
        return value

    registers = registers or ""

    def linear(offset, segment):
        descriptor = re.search(
            rf"(?m)^[ \t]*{segment}[ \t]*=[ \t]*[0-9a-fA-F]+[ \t]+([0-9a-fA-F]+)"
            r"(?:[ \t]+[0-9a-fA-F]+[ \t]+([0-9a-fA-F]+))?", registers)
        base = int(descriptor[1], 16) if descriptor else 0
        if base:
            out.append(f"{segment} base: 0x{base:08x}")
        address = int(offset[1], 16)
        if segment == "SS":
            cr0 = re.search(r"\bCR0=([0-9a-fA-F]+)", registers)
            efl = re.search(r"\bEFL=([0-9a-fA-F]+)", registers)
            flags = descriptor[2] if descriptor else None
            real_mode = cr0 is not None and not (int(cr0[1], 16) & 0x1)  # CR0.PE
            virtual_8086 = efl is not None and (int(efl[1], 16) & 0x20000) != 0  # EFLAGS.VM
            stack_16bit = flags is not None and not (int(flags, 16) & 0x00400000)  # SS.B
            if real_mode or virtual_8086 or stack_16bit:
                address &= 0xffff
        return (base + address) & 0xffffffff

    def capture():
        eip = re.search(r"EIP=([0-9a-fA-F]+)", registers)
        esp = re.search(r"ESP=([0-9a-fA-F]+)", registers)
        if eip:
            at = linear(eip, "CS")
            query(f"x/64i 0x{max(0, at - 96):08x}")
            query(f"x/512bx 0x{max(0, at - 256):08x}")
            # The image header, searched back from the stopped address page by page.
            first_page = at & ~0xfff
            last_page = max(0, first_page - 0x3f000)
            for page in range(first_page, last_page - 0x1000, -0x1000):
                head = query(f"x/2bx 0x{page:08x}", 400)
                if re.search(r":\s*0x4d\s+0x5a", head) or re.search(r":\s*0x4c\s+0x45", head):
                    query(f"x/1024bx 0x{page:08x}")
                    break
                out.pop()
            else:
                out.append(f"no header in 0x{last_page:08x}-0x{first_page + 0xfff:08x}")
        if esp:
            at = linear(esp, "SS")
            query(f"x/256wx 0x{at:08x}")
        # The xHCI controller's ring bases (ERSTBA, ERDP, CRCR, DCBAAP), read from its registers.
        pci = query("info pci", 20000)

        def words_of(text):
            return [int(w, 16) for line in text.splitlines() if ":" in line
                    for w in re.findall(r"0x([0-9a-fA-F]+)", line.split(":", 1)[1])]

        for block in re.split(r"\n(?=\s*Bus\s+\d+)", pci):
            bar = re.search(r"BAR0: (?:64|32) bit memory at (0x[0-9a-fA-F]+)", block)
            if not bar or "USB controller" not in block:
                continue
            base = int(bar[1], 16)
            cap = words_of(query(f"xp /8wx 0x{base:x}", 2000))
            if not cap:
                continue
            op = base + (cap[0] & 0xff)
            if re.search(r"\b(?:1b36:000d|1033:0194)\b", block, re.IGNORECASE):
                opw = words_of(query(f"xp /16wx 0x{op:x}", 2000))
                if len(cap) >= 7:
                    query(f"xp /8wx 0x{base + (cap[6] & ~0x1f) + 0x20:x}", 2000)
                if len(opw) >= 14:
                    dcbaap = (opw[13] << 32 | opw[12]) & ~0x3f
                    entries = words_of(query(f"xp /8gx 0x{dcbaap:x}", 2000)) if dcbaap else []
                    if entries:
                        out.append(f"DCBAA entry 0 (scratchpad array): 0x{entries[0]:x}")
                    if len(entries) > 1 and entries[1]:
                        query(f"xp /8gx 0x{entries[1] & ~0x3f:x}", 2000)
            else:
                query(f"xp /8wx 0x{op:x}", 2000)

        # Conventional memory and the HMA, physical, for the DOS structures (device chain).
        lowmem = logs_dir / f"{tag}-lowmem{suffix}.bin"
        try:
            if not save_memory(lambda command, args: qmp(
                    qmp_port, command, args, timeout=15, transaction_timeout=remaining(deadline)),
                    lowmem, 0x110000):
                raise q.QmpError("pmemsave failed or returned the wrong byte count")
        except MONITOR_ERRORS as exc:
            out.append(f"--- pmemsave\nunavailable: {exc}")
            raise MonitorUnavailable from exc
        query("info mem", 400000)
        query("info tlb", 400000)

    try:
        capture()
    except MonitorUnavailable:
        pass
    (logs_dir / f"{tag}-code{suffix}.txt").write_text("\n".join(out), encoding="ascii", errors="backslashreplace")


class LowMemoryWatch:
    """Keep changes in physical 0-0x2000 on one connection for this boot."""

    def __init__(self, port, proc, logs_dir, tag):
        self.stop = threading.Event()
        logs_dir = Path(logs_dir).resolve()

        def run():
            last = None
            start = time.monotonic()
            scratch = logs_dir / f"{tag}-low-now.bin"
            kept = 0
            try:
                with q.qmp_session(port, proc=proc, deadline=start + 10) as execute:
                    def sample(command, args):
                        result = execute(command, args, deadline=time.monotonic() + 10, allow_error=True)
                        if self.stop.is_set() or proc.poll() is not None:
                            return None
                        return result

                    while (not self.stop.is_set() and proc.poll() is None and kept < 400
                           and time.monotonic() - start < 3600):
                        saved = save_memory(sample, scratch, 0x2000)
                        if self.stop.is_set() or proc.poll() is not None:
                            break
                        if saved:
                            data = scratch.read_bytes()
                            if data != last:
                                kept += 1
                                at = time.monotonic() - start
                                (logs_dir / f"{tag}-low-{kept:03d}-{at:07.1f}s.bin").write_bytes(data)
                                last = data
                        self.stop.wait(2)
            except MONITOR_ERRORS:
                # A timed-out reply can still arrive. Do not reuse this connection.
                pass

        self.thread = threading.Thread(target=run, daemon=True)

    def start(self):
        self.thread.start()

    def join(self):
        if self.thread.ident is not None:
            self.thread.join()
