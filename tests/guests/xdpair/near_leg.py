"""Near XP q35 launch and input using the CM rig's host helpers."""
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time

# Direct-script and unittest entry points share the checked-in guest helper.
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import qemuguest as q
import screens

HOST = '/machine/peripheral/u4'
CABLE = '/machine/peripheral/xd0'


DEVICE_TOOL = 'RDCUDEV.EXE'
PACKAGE_FILES = ('rdcucm.inf', 'rdcucm.sys', 'rdcucmf.inf',
                 'rdcuhlpr.sys', 'rdcunet.inf', 'rdcunet.sys', 'rdcunet6.sys')
GUEST_SCRIPTS = ('XDLEG.CMD', 'XDNET.VBS')


def missing_inputs(a):
    files = [a.qemu, a.near_disk, a.near_tool,
             *(a.near_package / name for name in PACKAGE_FILES)]
    return ([path for path in files if not path.is_file()] +
            ([] if a.bios.is_dir() else [a.bios]))


def stage_medium(package, folder, tool):
    tool_image = tool.read_bytes()
    # The XP Net class installer can send wide notices to the ANSI handler.
    # Only the guest helper with wide queue handling resolves those paths.
    if b'SetupDefaultQueueCallbackW\0' not in tool_image:
        raise ValueError(f'{tool}: use the x86 RDCUDEV.EXE built from the current '
                         'tests/guests/rdcu-nt source (wide queue callbacks required)')
    medium = folder / 'medium'
    # A retry uses a fresh case directory so its FAT files and logs cannot mix.
    medium.mkdir()
    (medium / DEVICE_TOOL).write_bytes(tool_image)
    for name in PACKAGE_FILES:
        shutil.copyfile(package / name, medium / name)
    for name in GUEST_SCRIPTS:
        shutil.copyfile(Path(__file__).with_name(name), medium / name)


def guest_args(a, folder, host):
    disk = str(a.near_disk).replace(',', ',,')
    medium = str((folder / 'medium').absolute()).replace(',', ',,')
    args = ['-machine', 'q35,sata=off', '-display', a.display, '-S',
            '-rtc', 'base=localtime', '-snapshot',
            # Use the PCI resource and hot-plug settings of cmrig's XP L1.
            '-global', 'ICH9-LPC.acpi-pci-hotplug-with-bridge-support=off',
            '-global', 'q35-pcihost.pci-hole64-size=0',
            '-drive', f'if=none,id=os,format={a.near_format},file={disk}',
            '-device', 'piix3-ide,id=pide,bus=pcie.0,addr=0x1e',
            # Match the XP fixture's cmrig L1 BIOS geometry on the add-in PIIX.
            '-device', 'ide-hd,drive=os,bus=pide.0,unit=0,bootindex=0,'
                       'lcyls=1024,lheads=255,lsecs=63',
            '-drive', f'if=none,id=md0,format=raw,snapshot=on,file=fat:16:{medium}',
            '-device', 'ide-hd,drive=md0,bus=pide.0,unit=1',
            '-serial', 'file:' + str(folder / 'near-serial.log'),
            '-debugcon', 'file:' + str(folder / 'debugcon.log'),
            '-global', 'isa-debugcon.iobase=0xe9']
    # The CM rig's Alpine Ridge switch route, with port 1 cabled to Linux.
    for device in (
        'usb4-tunnel-port,id=tbrp,bus=pcie.0,addr=0x8.0,chassis=1,slot=1,usb4-dvsec=off',
        'usb4-tb3-usp,id=tbusp,bus=tbrp',
        'usb4-tb3-dsp,id=tbd0,bus=tbusp,addr=0.0,chassis=2,slot=0',
        'usb4-tb3-tunnel-dsp,id=tp0,bus=tbusp,addr=1.0,chassis=3,slot=1',
        'usb4-tb3-dsp,id=tbd2,bus=tbusp,addr=2.0,chassis=4,slot=2',
        'usb4-tb3-xhci,id=tbxhci,bus=tbd2,addr=0.0',
        host,
    ):
        args += ['-device', device]
    return args


def start(args, log):
    with log.open('wb') as stream:
        return subprocess.Popen(args, stdout=stream, stderr=subprocess.STDOUT)


def qmp(port, command, arguments=None):
    return q.qmp(port, command, arguments, transaction_timeout=5)


def wait_ready(process, probe, timeout):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline and process.poll() is None:
        try:
            return probe()
        except (OSError, q.QmpError):
            time.sleep(0.25)
    raise RuntimeError('QEMU endpoint unavailable, see its stdout log')


def stop(process):
    if process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=5)


def read_text(path, start=0):
    """Read only complete file records, even if QEMU is still writing."""
    try:
        with path.open('rb') as stream:
            stream.seek(start)
            data = stream.read()
    except FileNotFoundError:
        return '', start
    end = data.rfind(b'\n') + 1
    return data[:end].decode('ascii', errors='replace'), start + end


def run_guest(port, layout, command):
    # Same Run dialog and PS/2 keyboard injection as the NT CM rig.
    q.send_chord(port, 'meta_l-r', layout)
    time.sleep(1)
    q.send_text(port, command, layout)
    q.send_chord(port, 'ret', layout)


def provision(process, port, folder, layout, boot_wait=90):
    """Retry typing setup until COM1 acknowledges it, then wait for its result."""
    serial = folder / 'near-serial.log'
    _, offset = read_text(serial)
    watch_log = folder / 'near-setup.log'

    def note(message):
        with watch_log.open('a', encoding='ascii') as stream:
            stream.write(message + '\n')

    watcher = screens.Watcher(port, layout, 'xp', str(folder), note, any_size_logo=True)
    deadline = time.monotonic() + boot_wait + 90
    next_input = time.monotonic() + boot_wait
    next_look = next_input
    began = False
    failure = ''
    while time.monotonic() < deadline and process.poll() is None:
        chunk, offset = read_text(serial, offset)
        for line in chunk.splitlines():
            if line == 'XD setup begin' and not began:
                began = True
                deadline = time.monotonic() + 240
            elif line.startswith('XD setup failed '):
                failure = line.rsplit(' ', 1)[-1]
            elif line == 'XD setup 0' and began:
                return
            elif line == 'XD setup 1' and began:
                raise RuntimeError('XP setup failed at ' + (failure or 'an unknown step'))
        acted = False
        if time.monotonic() >= next_look:
            watcher.boot = False
            acted = watcher.look()
            next_look = time.monotonic() + 5
        if not began and not acted and not watcher.boot and time.monotonic() >= next_input:
            # XP can assign either letter depending on the base's IDE history.
            command = (r'cmd /c for %d in (D E) do @if exist %d:\XDLEG.CMD '
                       r'call %d:\XDLEG.CMD setup')
            note('Typed ' + command)
            run_guest(port, layout, command)
            next_input = time.monotonic() + 20
        time.sleep(1)
    if process.poll() is not None:
        raise RuntimeError(f'XP QEMU exited during setup with status {process.returncode}')
    raise TimeoutError('XP setup did not finish on COM1' if began else
                       'XP did not start setup from the transfer disk on COM1')


def save_screen(port, folder):
    try:
        q.shot(port, str(folder / 'near-screen.png'), str(folder / 'near-screen.ppm'))
    except (OSError, q.QmpError, ValueError, IndexError):
        pass


def probe(port, folder, layout, action, timeout=15):
    """Run a provisioned XP command and read its tagged COM1 status."""
    serial = folder / 'near-serial.log'
    _, offset = read_text(serial)
    run_guest(port, layout, r'C:\XDLEG.CMD ' + action)
    deadline = time.monotonic() + timeout
    marker = re.compile(r'^XD ' + re.escape(action) + r' ([01])\s*$', re.M)
    while time.monotonic() < deadline:
        output, offset = read_text(serial, offset)
        if match := marker.search(output):
            return match[1] == '0'
        time.sleep(0.25)
    raise TimeoutError('XP did not complete ' + action + ' on COM1')


def debug_records(text):
    # cm.ms is the guest's millisecond clock. The ring can emit whole
    # batches at once, so host file arrival cannot time rediscovery asks.
    timestamp = None
    for line in text.splitlines():
        if line.startswith('cm.ms='):
            match = re.fullmatch(r'cm\.ms=([0-9a-fA-F]{8})', line)
            timestamp = int(match[1], 16) if match else None
        yield timestamp, line
