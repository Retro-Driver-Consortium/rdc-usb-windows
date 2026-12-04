r"""One reading of the Own boot VxD (RDCUMSBV.VXD) loading on Windows 98 SE or ME
(design record 0223). Headless QEMU, no USB controller, the vm9x.py machine.

  python run_msbv.py --base IMAGE --vxd RDCUMSBV.VXD --work NEWFOLDER --port N
                     [--qemu qemu-system-x86_64.exe] [--desktop-wait SECONDS]
                     [--other-e9 debugcon.log]

Start a: the desktop is waited for, INSTM.BAT run from the medium (the VxD
copied to the system folder, the INF's [386Enh] device= line added), the
guest restarted. Start b: the cold boot; the VxD's own lines on port 0E9h and
the guest's SYSTEM.INI on COM1 are judged by msbv_eval.py. --other-e9 names
the E9 log of another image's reading: its Init-time lines must match word
for word. Exit 0 PASS, 2 FAIL, 3 the rig failed. The image is only read (an
overlay is made); the work folder is the caller's and is not removed.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.environ.get('VM9X', os.path.join(HERE, '..', 'rdcu-9x')))
import msbv_eval  # noqa: E402
import vm9x  # noqa: E402


def ns(**kw):
    return argparse.Namespace(**kw)


def serial_text(work, tag):
    p = os.path.join(work, 'serial-%s.log' % tag)
    return open(p, 'r', errors='replace').read() if os.path.exists(p) else ''


def wait_gone(proc, seconds):
    t = time.time()
    while time.time() - t < seconds:
        if proc.poll() is not None:
            return True
        time.sleep(3)
    return False


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument('--base', required=True)
    ap.add_argument('--vxd', required=True)
    ap.add_argument('--work', required=True)
    ap.add_argument('--port', type=int, required=True)
    ap.add_argument('--qemu', default=os.environ.get('RDCU_QEMU') or shutil.which('qemu-system-x86_64'))
    ap.add_argument('--desktop-wait', type=int, default=75)
    ap.add_argument('--boot-wait', type=int, default=150)
    ap.add_argument('--other-e9')
    a = ap.parse_args(argv)
    work = os.path.abspath(a.work)
    if os.path.exists(work):
        print('the work folder exists already: a reading starts from a new one')
        return 3
    vm9x.MACHINE[:] = ['-machine', 'pc,usb=off', '-cpu', 'pentium3', '-m', '256']
    vm9x.CONTROLLERS['none'] = []
    os.makedirs(os.path.join(work, 'screens'))
    medium = os.path.join(work, 'medium')
    shutil.copytree(os.path.join(HERE, 'guest'), medium)
    for name in os.listdir(medium):
        p = os.path.join(medium, name)
        data = open(p, 'rb').read().replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')
        open(p, 'wb').write(data)
    shutil.copy(a.vxd, os.path.join(medium, 'VXD.BIN'))
    qi = vm9x.qemu_img(a.qemu)
    info = json.loads(subprocess.run([qi, 'info', '--force-share', '--output=json', a.base],
                                     capture_output=True, text=True, check=True).stdout)
    subprocess.run([qi, 'create', '-q', '-f', 'qcow2', '-b', os.path.abspath(a.base), '-F', info['format'],
                    os.path.join(work, 'disk.qcow2')], check=True)

    def start(tag):
        return vm9x.start(ns(dir=work, port=a.port, tag=tag, qemu=a.qemu, controller='none', controller_props=None,
                             sleep=False, cdrom=None, qemu_arg=[]))

    def run(line):
        subprocess.run([sys.executable, '-I', os.path.join(HERE, '..', 'rdcu-9x', 'vm9x.py'),
                        '--port', str(a.port), '--qemu', a.qemu, 'run', line],
                       check=False, capture_output=True)

    result = {'vxd': os.path.abspath(a.vxd), 'sha256': vm9x.sha256(a.vxd), 'base': os.path.abspath(a.base)}
    proc = start('a')
    try:
        time.sleep(a.desktop_wait)
        for _ in range(3):
            run(r'D:\INSTM.BAT')
            time.sleep(25)
            if 'INSTALLED' in serial_text(work, 'a'):
                break
        if 'INSTALLED' not in serial_text(work, 'a'):
            result['verdict'] = 'RIG: INSTM.BAT did not report'
            json.dump(result, open(os.path.join(work, 'result.json'), 'w'), indent=1)
            return 3
        time.sleep(10)
        run('rundll32.exe shell32.dll,SHExitWindowsEx 2')
        if not wait_gone(proc, 240):
            result['verdict'] = 'RIG: the guest did not restart'
            json.dump(result, open(os.path.join(work, 'result.json'), 'w'), indent=1)
            return 3
    finally:
        if proc.poll() is None:
            proc.kill()
    proc = start('b')
    try:
        time.sleep(a.boot_wait)
        try:
            vm9x.shot(a.port, os.path.join(work, 'screens', 'b-desktop.png'))
        except Exception:
            pass
        for _ in range(3):
            run(r'D:\CHKM.BAT')
            time.sleep(25)
            if 'CHK-END' in serial_text(work, 'b'):
                break
    finally:
        if proc.poll() is None:
            proc.kill()
    e9p = os.path.join(work, 'debugcon-b.log')
    if not os.path.exists(e9p):
        result['verdict'] = 'RIG: no E9 log (QEMU ended early)'
        json.dump(result, open(os.path.join(work, 'result.json'), 'w'), indent=1)
        return 3
    e9 = open(e9p, 'r', errors='replace').read()
    ser = serial_text(work, 'b')
    ok, rows = msbv_eval.judge(e9, ser, os.path.getsize(a.vxd))
    result['rows'] = rows
    seen = []
    for st in msbv_eval.stages(e9):
        if st not in seen:
            seen.append(st)
    result['stages'] = seen
    result['e9_lines'] = len(msbv_eval.lines(e9))
    if a.other_e9:
        other = open(a.other_e9, 'r', errors='replace').read()
        same = msbv_eval.same_words(e9, other)
        result['same_init_lines_as_other'] = same
        ok = ok and same
    result['verdict'] = 'PASS' if ok else 'FAIL'
    json.dump(result, open(os.path.join(work, 'result.json'), 'w'), indent=1)
    print(json.dumps(result, indent=1))
    return 0 if ok else 2


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
