
"""Retrieve Windows crash dumps from a stopped guest's disk overlay."""
import hashlib
from pathlib import Path
import shutil
import struct
import subprocess

# XP writes the dump into the paging file at the stop. A later boot would
# copy it to MEMORY.DMP and the minidump folder. The rig never reboots a
# stopped guest, so the paging file is read directly, and the minidump is
# derived from it offline with the kernel debugger (.dump /m).
DUMP_PATHS = ('WINDOWS\\MEMORY.DMP', 'WINDOWS\\Minidump\\*', 'pagefile.sys')
PAGEFILE_DUMP = 'MEMORY-PAGEFILE.DMP'
MINIDUMP = 'MEMORY-PAGEFILE-MINI.DMP'
CONVERT_LIMIT = 1800
EXTRACT_LIMIT = 1800
DEBUGGER_LIMIT = 1800
# DUMP_HEADER32 DumpType values.
FULL, SUMMARY, TRIAGE = 1, 2, 4


def seven_zip(settings):
    """The 7-Zip console named by tools.7z, else one on PATH."""
    tool = settings.get('tools', {}).get('7z') or shutil.which('7z')
    if not tool:
        return None
    path = Path(tool)
    if path.is_dir():
        path = path / '7z.exe'
    return str(path) if path.is_file() else None


def sha256(path):
    digest = hashlib.sha256()
    with open(path, 'rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def debugger(settings):
    """The kd.exe named by site.json tools.kd, or None. tools.kd_sha256, when set, must match it."""
    tools = settings.get('tools', {})
    tool = tools.get('kd')
    if not tool:
        return None
    path = Path(tool)
    if path.is_dir():
        path = path / 'kd.exe'
    if not path.is_file():
        return None
    pin = tools.get('kd_sha256')
    if pin and sha256(path) != pin.lower():
        raise ValueError('kd.exe failed its site hash check')
    return str(path)


def header(path):
    """Read the bugcheck from a Windows dump header, or None.

    An x86 header (DUMP_HEADER32) also gives DumpType at 0xF88 and
    RequiredDumpSpace at 0xFA0, which say whether the file holds the dump.
    """
    with open(path, 'rb') as stream:
        head = stream.read(0x1000)
    if head[:8] == b'PAGEDUMP' and len(head) >= 0x3C:
        code, *params = struct.unpack_from('<5I', head, 0x28)
        width = 8
    elif head[:8] == b'PAGEDU64' and len(head) >= 0x60:
        code = struct.unpack_from('<I', head, 0x38)[0]
        params = struct.unpack_from('<4Q', head, 0x40)
        width = 16
    else:
        return None
    found = dict(signature=head[:8].decode('ascii'), code=f'0x{code:08X}',
                 parameters=[f'0x{value:0{width}X}' for value in params])
    if found['signature'] == 'PAGEDUMP' and len(head) >= 0xFA8:
        found['dump_type'] = struct.unpack_from('<I', head, 0xF88)[0]
        found['required_bytes'] = struct.unpack_from('<Q', head, 0xFA0)[0]
    return found


def usable(info, size):
    """(True, kind) when the header and size describe a whole dump, else (False, why)."""
    if not isinstance(info, dict) or info.get('signature') not in ('PAGEDUMP', 'PAGEDU64'):
        return False, 'no dump header'
    if info['signature'] != 'PAGEDUMP' or 'dump_type' not in info:
        return False, 'header only: dump type and size not checked for this header'
    kind = {FULL: 'complete', SUMMARY: 'kernel', TRIAGE: 'mini'}.get(info['dump_type'])
    if kind is None:
        return False, f'header only: dump type {info["dump_type"]}'
    required = info.get('required_bytes')
    if type(required) is not int or required <= 0x1000:
        return False, 'header only: no dump size in the header'
    if size < required:
        return False, f'incomplete: {size} bytes of the {required} the header requires'
    return True, kind


def minidump(kd, full, out, symbols=None):
    """Derive a minidump from a complete dump with kd .dump /m and check it opens."""
    full, out = Path(full), Path(out)
    source = header(full)
    out.unlink(missing_ok=True)
    command = [kd, '-z', str(full)] + (['-y', symbols] if symbols else [])
    reply = subprocess.run(command + ['-c', f'.dump /m "{out}"; q'], capture_output=True, text=True,
                           errors='replace', timeout=DEBUGGER_LIMIT)
    if not out.is_file():
        raise RuntimeError(f'kd .dump /m wrote no file (exit {reply.returncode}): {reply.stdout.strip()[-300:]}')
    info = header(out)
    if (not info or info.get('dump_type') != TRIAGE or source is None
            or (info['code'], info['parameters']) != (source['code'], source['parameters'])):
        raise RuntimeError(f'derived minidump header {info} does not match {source}')
    check = subprocess.run([kd, '-z', str(out)] + (['-y', symbols] if symbols else []) + ['-c', 'q'],
                           capture_output=True, text=True, errors='replace', timeout=DEBUGGER_LIMIT)
    if 'Mini Kernel Dump File' not in check.stdout:
        raise RuntimeError(f'kd did not open the derived minidump: {check.stdout.strip()[-300:]}')
    return dict(source=f'kd .dump /m {full.name}', size=out.stat().st_size, sha256=sha256(out), header=info,
                checked='kd opened it as a Mini Kernel Dump File')


def verify(path, claimed):
    """Compare a collected dump file with its result.json record. Return a problem or None."""
    path = Path(path)
    if not isinstance(claimed, dict):
        return 'no record'
    try:
        size = path.stat().st_size
    except OSError:
        return 'file missing'
    if size != claimed.get('size'):
        return f'size {size} differs from the recorded {claimed.get("size")}'
    if sha256(path) != str(claimed.get('sha256', '')).lower():
        return 'SHA-256 differs from the recorded one'
    info, recorded = header(path), claimed.get('header')
    if (info is None) != (recorded is None) or (info and (
            not isinstance(recorded, dict) or (info['signature'], info['code'], info['parameters'])
            != (recorded.get('signature'), recorded.get('code'), recorded.get('parameters')))):
        return 'header differs from the recorded one'
    return None


def retrieve(qemu_img, seven, overlay, scratch, dest):
    """Copy the dump files out of the overlay chain into dest, with hashes."""
    scratch, dest = Path(scratch), Path(dest)
    flat = scratch / 'crash-flat.qcow2'
    out = scratch / 'crash-extract'
    record = dict(overlay=str(overlay), files={}, paths=list(DUMP_PATHS))
    try:
        # 7-Zip reads qcow2, MBR and NTFS, but not a backing chain.
        subprocess.run([qemu_img, 'convert', '-O', 'qcow2', str(overlay), str(flat)],
                       check=True, capture_output=True, timeout=CONVERT_LIMIT)
        reply = subprocess.run([seven, 'x', '-y', '-o' + str(out), str(flat), *DUMP_PATHS],
                               capture_output=True, text=True, errors='replace', timeout=EXTRACT_LIMIT)
        record['seven_zip_exit'] = reply.returncode
        if reply.returncode > 1:
            raise RuntimeError(f'7-Zip exited {reply.returncode}: {reply.stderr.strip()[-300:]}')
        dest.mkdir(parents=True, exist_ok=True)
        for path in sorted(p for p in out.rglob('*') if p.is_file()):
            source = path.relative_to(out).as_posix()
            info = header(path)
            if source.casefold() == 'pagefile.sys':
                if info is None:
                    record['pagefile'] = 'no dump header'
                    continue
                name = PAGEFILE_DUMP
            else:
                name = source.split('/', 1)[1] if source.upper().startswith('WINDOWS/') else source
            target = dest / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.move(str(path), str(target))
            size = target.stat().st_size
            whole, kind = usable(info, size)
            record['files'][name] = dict(source=source, size=size, sha256=sha256(target), header=info,
                                         usable=whole, kind=kind)
    finally:
        flat.unlink(missing_ok=True)
        shutil.rmtree(out, ignore_errors=True)
    return record
