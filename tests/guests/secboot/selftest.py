"""Host self-test of run_secboot.py and mkvars.py (no QEMU, no guest):
python selftest.py"""

import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run_secboot as r   # noqa: E402
import mkvars             # noqa: E402

fails = []
n = [0]


def check(ok, what):
    n[0] += 1
    if not ok:
        fails.append(what)
        print('FAIL', what)


lines = ['E0 EXIT mbr2gpt-validate 0', 'E0 EXIT mbr2gpt-convert 0', 'E0 CHECK esp-fallback PASS',
         'E0 CHECK uefi-boot PASS', 'E0 CHECK secureboot-on PASS', 'E0 EXIT list-before 0',
         'E0 CHECK not-wow64 PASS', 'E0 EXIT install 1',
         'E0 CHECK refusal-text PASS', 'E0 CHECK refusal-nothing PASS', 'E0 CHECK no-driver-added PASS',
         'E0 CHECK no-driver-file PASS', 'E0 END']
rows, verdict = r.evaluate(lines)
check(verdict == 'PASS' and all(v == 'PASS' for _, v in rows), 'every row read: PASS')
rows, verdict = r.evaluate(lines[:-1])
check(verdict == 'INCOMPLETE', 'no END: INCOMPLETE')
rows, verdict = r.evaluate([l.replace('install 1', 'install 0') for l in lines])
check(verdict == 'FAIL' and dict(rows)['install-refused-exit-1'] == 'FAIL (exit 0)', 'an install that ran: FAIL')
rows, verdict = r.evaluate(lines[:3] + ['E0 CHECK secureboot-on FAIL x'])
check(verdict == 'FAIL', 'Secure Boot off: FAIL')
# the first smoke's fault: the 32-bit installer refused under WOW64, exit 1
wow = [l for l in lines if not l.startswith(('E0 CHECK refusal-text', 'E0 CHECK not-wow64', 'E0 EXIT list-before'))] +     ['E0 EXIT list-before 1', 'E0 CHECK not-wow64 FAIL x', 'E0 CHECK refusal-text FAIL x']
rows, verdict = r.evaluate(wow)
check(verdict == 'FAIL' and dict(rows)['install-refused-exit-1'].startswith('FAIL (exit 1, not'),
      'an exit 1 that is not the Secure Boot refusal: FAIL')
check(dict(rows)['installer-list-exit-0'] == 'FAIL (exit 1)', 'the list run refused: FAIL')
rows, verdict = r.evaluate(['E0 END already'])
check(dict(rows)['end'] == 'NOT READ', 'END already is not an END')

base = ['-machine', 'pc', '-accel', 'tcg,thread=multi', '-cpu', 'qemu64', '-name', 'x', '-drive', 'if=none,id=hd0,file=a',
        '-device', 'ide-hd,drive=hd0,bus=ide.0,unit=0', '-drive', 'if=none,id=md0,file=b',
        '-device', 'ide-hd,drive=md0,bus=ide.0,unit=1', '-device', 'qemu-xhci,id=xh', '-boot', 'order=c']
u = r.uefi_args(base, 'code.fd', 'vars.fd')
check(u[u.index('-machine') + 1] == 'q35,smm=on', 'q35 with SMM')
check('-boot' not in u, 'no BIOS boot order')
check(u.count('ide-hd,drive=hd0,bus=pide.0,unit=0') == 1 and u.count('ide-hd,drive=md0,bus=pide.0,unit=1') == 1,
      'disk and medium on the PIIX3 controller')
check('piix3-ide,id=pide,addr=1e.0' in u, 'the controller is added')
# QEMU reads -device in order: "Bus 'pide.0' not found" when the controller
# comes after the disks (the rig shakedown's fault).
check(u.count('piix3-ide,id=pide,addr=1e.0') == 1 and
      u.index('piix3-ide,id=pide,addr=1e.0') < min(u.index('ide-hd,drive=hd0,bus=pide.0,unit=0'),
                                                   u.index('ide-hd,drive=md0,bus=pide.0,unit=1')) and
      u[u.index('piix3-ide,id=pide,addr=1e.0') - 1] == '-device', 'the controller is declared before its disks')
check(u.count('if=pflash,format=raw,unit=0,readonly=on,file=code.fd') == 1 and
      u.count('if=pflash,format=raw,unit=1,file=vars.fd') == 1, 'two flash units')
check('driver=cfi.pflash01,property=secure,value=on' in u, 'secure flash')
try:
    r.uefi_args(['-machine', 'pc', '-accel', 'tcg', '-boot', 'order=c'], 'c', 'v')
    check(False, 'foreign arguments refused')
except ValueError:
    check(True, 'foreign arguments refused')

# The UEFI start runs on TCG only: WHPX has no system management mode (the
# second smoke's UEFI start stopped at QEMU's refusal).
w = r.uefi_args(base[:2] + ['-accel', 'whpx'] + base[2:], 'code.fd', 'vars.fd')
check('whpx' not in w and w[w.index('-accel') + 1] == 'tcg,thread=multi' and w.count('-accel') == 1,
      'WHPX dropped, TCG kept')
check(u.count('-accel') == 1, 'TCG alone kept as it was')
try:
    r.uefi_args([x for x in base if x not in ('-accel', 'tcg,thread=multi')], 'c', 'v')
    check(False, 'no TCG: refused')
except ValueError:
    check(True, 'no TCG: refused')
# start_qemu adds WHPX itself for a vetted profile; inside TcgForced it
# leaves the arguments as given, and the variable is as it was after.
saved = os.environ.pop(r.q.ACCEL_VAR, None)
x64 = 'qemu-system-x86_64.exe'
check(r.q.accel_args(x64, u, guest='1064pc')[0][u.index('-accel') + 1] == 'whpx', '1064pc gets WHPX by default')
with r.TcgForced():
    got, how = r.q.accel_args(x64, u, guest='1064pc')
    check(got == u and how == 'tcg forced', 'TcgForced: TCG only')
check(r.q.ACCEL_VAR not in os.environ, 'TcgForced: the variable unset again')
os.environ[r.q.ACCEL_VAR] = 'whpx'
with r.TcgForced():
    pass
check(os.environ[r.q.ACCEL_VAR] == 'whpx', 'TcgForced: the variable as it was')
if saved is None:
    os.environ.pop(r.q.ACCEL_VAR, None)
else:
    os.environ[r.q.ACCEL_VAR] = saved

# 10 x64's set-up line goes into the Run box: its Start menu search sends a
# typed path to the web search (the first smoke's screens).
check(r.run_e0.PROFILES['1064pc'].get('elevated') == 'runbox', '1064pc sets up through the Run box')

# The package's 64-bit half is required before any guest starts.
import tempfile   # noqa: E402
with tempfile.TemporaryDirectory() as tmp:
    try:
        r.check_x64_package(tmp)
        check(False, 'a package with no nt-x64 is refused')
    except SystemExit as e:
        check('RDCUIN64.EXE' in str(e) and 'nt-x64/rdcuxhci.sys' in str(e), 'a package with no nt-x64 is refused')
    for p in ('tools/rdcuinst/RDCUIN64.EXE', 'nt-x64/rdcuxhci.inf', 'nt-x64/rdcuxhci.sys'):
        f = os.path.join(tmp, *p.split('/'))
        os.makedirs(os.path.dirname(f), exist_ok=True)
        open(f, 'wb').close()
    try:
        r.check_x64_package(tmp)
        check(True, 'a package with nt-x64 is taken')
    except SystemExit:
        check(False, 'a package with nt-x64 is taken')

c = mkvars.command('py', 't', 'o')
check('--enroll-redhat' in c and '--sb' in c and c[c.index('-i') + 1] == 't', 'mkvars command')

text = open(os.path.join(HERE, 'guest', 'SBLEG.CMD'), 'rb').read().decode('ascii')
labels = set(re.findall(r'^:(\w+)', text, re.M))
for g in re.findall(r'goto (\w+)', text):
    check(g.lower() == 'eof' or g in labels, 'goto %s has a label' % g)
for g in re.findall(r'call :(\w+)', text):
    check(g in labels, 'call :%s has a label' % g)
# every row's key is something the guest says
for name, kind, key, want in r.ROWS:
    check(('E0 CHECK %s ' % key in text) if kind == 'check' else ('E0 EXIT %s ' % key in text),
          'the guest says %s %s' % (kind, key))
# every installer run is the system's own architecture's (%XI%), never the
# 32-bit RDCUINST.EXE named directly, which refuses on 64-bit Windows
runs = re.findall(r'rdcuinst\\(\S+) /', text)
check(len(runs) == 3 and all(x == '%XI%' for x in runs), 'the installer runs are %XI%')
check('"%PROCESSOR_ARCHITECTURE%"=="AMD64" set "XI=RDCUIN64.EXE"' in text, 'XI is RDCUIN64.EXE on x64')
# mountvol /S fails on the BIOS start (the second smoke): the EFI system
# partition's number read by its GPT type, the letter given by diskpart
# and taken away again.
check("GptType -eq '{c12a7328-f81f-11d2-ba4b-00a0c93ec93b}'" in text, 'the ESP found by its GPT type')
i_mv, i_ps = text.index('mountvol S: /S'), text.index('Get-Partition -DiskNumber 0')
i_as, i_rm = text.index('echo assign letter=S'), text.index('echo remove letter=S')
check(i_mv < i_ps < i_as < text.index(':haveesp') < i_rm, 'mountvol first, then the number, assign, remove')
check(text.count('echo select partition %XP%') == 2 and text.count('echo select disk 0') == 2,
      'both diskpart scripts select the ESP on disk 0')
check('findstr /r /x "[0-9][0-9]*"' in text, 'the number is checked before diskpart')

print('%d checks, %d failed' % (n[0], len(fails)))
sys.exit(1 if fails else 0)
