"""Lane treefreeze rig: pins, local staging and dry run. Launches no process,
starts no QEMU and submits no job.

  python -I -B stage.py --package <candidate.zip> --out <new folder in this rig>
                        [--leg e-late-cli|c|c-uas-disk|c-uas-device] [--helper <new E0HELP.EXE>]
                        [--package-pin <file>] [--dry-run]
  python -I -B stage.py --package <candidate.zip> --leg e-late-cli
  python -I -B stage.py --make-package-pin <candidate.zip> --package-pin package.pin
  python -I -B stage.py --make-package-pin <candidate.zip> --leg c --package-pin package.pin.c

Without --leg, build one kit with --out <name> (tf13 uses rig12).
Copy the same stage to either or both of these destinations and verify each
copy against stage-sha256.json:
  box3    C:/remote-usage/scratch/treefreeze/<name>/stage
  remote  D:/remote-usage/scratch/treefreeze/<name>/stage

With --leg e-late-cli or --leg c, the same kit serves the local and remote
layouts. Box 2 uses rig12/stage for E and rig12c/stage for C. C includes the
pinned x98upg source files and seed; its backing base stays in bases.
Box 2 uses scratch/stall120/qhub2/bin for E and
scratch/treefreeze/rdc-models2/bin for C, both under D:/remote-usage.

Pins, each ONE file holding the expected build:
  helper.pin   SHA-256 of the shared stress/E0 E0HELP.EXE. The same pin is
               checked at staging, at boot preflight and in the verdict.
  package.pin  "<sha256>  <name>" lines: the candidate ZIP and its 98 SE payload
               (rdcuxhci.sys, rdcutr32.exe, class drivers). Written only by an
               explicit --make-package-pin; staging and the runner refuse any
               package whose digests differ, and the verdict compares the host
               and guest (active path) digests with it.
  guiej.sha256 GUIEJ.EXE, written by build-guiej.ps1.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import run_usbdrv as install  # noqa: E402

PIN_FILE = HERE / 'helper.pin'
PACKAGE_PIN_FILE = HERE / 'package.pin'
PACKAGE_PIN_C_FILE = HERE / 'package.pin.c'
X98UPG_MANIFEST = Path('E:/rdc-usb-scratch/x98upg/BOX3-STAGE-SHA256.json')
REMOTE_ROOTS = {'box3': 'C:/remote-usage', 'remote': 'D:/remote-usage'}
LOCAL_STAGE = HERE / 'stage-local' / 'stage'
LOCAL_STAGE_C = HERE / 'stage-local-c' / 'stage'
REMOTE_STAGE_NAMES = {'e-late-cli': 'rig12', 'c': 'rig12c'}
BASE = 'w98se-nonusb.qcow2'
BASE_SHA256 = install.STOCK_98
CD = 'win98se-4.10.2222.iso'
CD_SHA256 = 'c048c31e414e3fe4fec1cdbba42c62452f7df5e9f3afd62464823de4def7f584'
INSTALLER = 'tools/rdcuinst/RDCUINST.EXE'
TREE = 'tools/rdcutree/RDCUTR32.EXE'
QEMU_FLAVOUR = b'RDCUXHCI_FLAVOUR_QEMU'
RELEASE_FLAVOUR = b'RDCUXHCI_FLAVOUR_RELEASE'
SERIAL = {'bot': 'X98BOT01', 'uas': 'X98UAS01', 's1': 'SDS1', 's2': 'SDS2', 's3': 'SDS3'}
MODEL = 'QEMU HARDDISK'
PAYLOAD = {
    'rdcutr32.exe': TREE, 'rdcuinst.exe': INSTALLER,
    'rdcuxhci.sys': '98-me/rdcuxhci.sys', 'rdcumsc.sys': '98-me/rdcumsc.sys',
    'rdcumsio.pdr': '98-me/rdcumsio.pdr', 'rdcuas.sys': 'USBDRV/uas/98-me/rdcuas.sys',
    'rdcuasio.pdr': 'USBDRV/uas/98-me/rdcuasio.pdr',
}
CLASS = {'bot': ('rdcumsc.sys', 'rdcumsio.pdr'), 'uas': ('rdcuas.sys', 'rdcuasio.pdr'),
         's1': ('rdcumsc.sys', 'rdcumsio.pdr'), 's2': ('rdcumsc.sys', 'rdcumsio.pdr'),
         's3': ('rdcumsc.sys', 'rdcumsio.pdr')}

# leg: (disk, row, operation, held, upgrade, responsiveness)
LEGS = {
    'a-bot-disk': ('bot', 'disk', 'stop', False, False, False),
    'a-bot-device': ('bot', 'device', 'stop', False, False, False),
    'a-uas-disk': ('uas', 'disk', 'stop', False, False, False),
    'a-uas-device': ('uas', 'device', 'stop', False, False, False),
    'a-bot-disk-cli': ('bot', 'disk', 'disk-cli', False, False, False),
    'a-uas-disk-cli': ('uas', 'disk', 'disk-cli', False, False, False),
    'b-stop': ('uas', 'device', 'stop', False, False, True),
    'b-descriptors': ('uas', 'device', 'descriptors', False, False, True),
    'b-held-stop': ('uas', 'device', 'stop', True, False, True),
    'c-uas-disk': ('uas', 'disk', 'stop', False, True, False),
    'c-uas-device': ('uas', 'device', 'stop', False, True, False),
    'd-bot-uas': ('bot', 'disk', 'pair', False, False, False),
    # Leg E: UAS remains mounted across S1's stop, unplug and late arrivals.
    'e-late-cli': ('s1', 'device', 'cli', False, False, False),
}
DISK_GUI = ('a-bot-disk', 'a-uas-disk')
DISK_CLI = ('a-bot-disk-cli', 'a-uas-disk-cli')
# shake3 split root ports, with the SS and HS sides of one hub at 1/5.
GUI_PORT = ('2', '3')  # Root ports by fixture slot on GUI and disk-CLI legs.
E_PORT = {'h3': ('1', '5000'), 'uas': ('1.3', '5000'), 's1': ('1.1', '5000'),
          's2': ('5.2', '480'), 's3': ('6', '480')}


def usb_port_matches(line, disk, port, speed):
    return isinstance(line, str) and re.fullmatch(
        rf'Device [^,]+, Port {re.escape(port)}, Speed {speed}(?:\.0+)? *Mb/s, .*, ID: {re.escape(disk)}',
        line) is not None


# Leg E's other two disks, plugged with S1 at the "plug-all" checkpoint.
LATER = {'e-late-cli': ('s2', 's3')}
# Leg D's second disk: (disk, row). Stopped within ~1 s of the first's unplug.
SECOND = {'d-bot-uas': ('uas', 'disk')}
HELD = tuple(leg for leg, spec in LEGS.items() if spec[3])
UPGRADE = tuple(leg for leg, spec in LEGS.items() if spec[4])

STAGE_FILES = [
    'run_treefreeze.py', 'run_usbdrv.py', 'tree_wizard.py', 'wizard_font.py', 'stuck.py', 'USBREAD.VBS', 'helper_stream.py',
    'stage.py', 'verdict.py', 'leg.ps1', 'GUIEJ.EXE', 'guiej.sha256', 'E0HELP.EXE',
    'GUIRUN.VBS', 'helper.pin', 'upgrade_source.py', 'upgrade/runner-pin.json',
]


def package_pin_path(leg):
    return PACKAGE_PIN_C_FILE if leg in UPGRADE else PACKAGE_PIN_FILE


def disks(leg):
    """Every disk a leg plugs, first one first."""
    if leg in LATER:
        return ['s1', 'uas']
    return [LEGS[leg][0]] + ([SECOND[leg][0]] if leg in SECOND else [])


def pinned_names(leg):
    names = ['rdcuxhci.sys', 'rdcutr32.exe']
    for disk in disks(leg):
        names += [n for n in CLASS[disk] if n not in names]
    return names


def model(leg):
    return 'StoreJet' if leg in UPGRADE else MODEL


def sha(path):
    with Path(path).open('rb') as file:
        return hashlib.file_digest(file, 'sha256').hexdigest()


def pinned_text(path, digest):
    # Vendored text is pinned by its bytes in either line-ending form: a
    # checkout may use CRLF where the pin was taken on LF, or the reverse.
    data = Path(path).read_bytes().replace(bytes([13, 10]), bytes([10]))
    forms = (data, data.replace(bytes([10]), bytes([13, 10])))
    return any(hashlib.sha256(form).hexdigest() == digest for form in forms)


def pin(path=PIN_FILE):
    value = Path(path).read_text(encoding='ascii').strip().lower()
    if not re.fullmatch(r'[0-9a-f]{64}', value):
        raise ValueError(f'{Path(path).name} must hold one SHA-256')
    return value


def read_package_pin(path=PACKAGE_PIN_FILE):
    """{name: sha256} from package.pin; every PAYLOAD name and 'package' required."""
    path = Path(path)
    if not path.is_file():
        raise ValueError(f'{path.name} missing: the candidate package is not pinned yet '
                         '(stage.py --make-package-pin <zip> --package-pin <file>)')
    out = {}
    for line in path.read_text(encoding='ascii').splitlines():
        if line.strip():
            m = re.fullmatch(r'([0-9a-f]{64})  (\S+)', line.strip())
            if not m or m[2] in out:
                raise ValueError(f'{path.name}: bad line {line!r}')
            out[m[2]] = m[1]
    missing = sorted((set(PAYLOAD) | {'package'}) - set(out))
    if missing:
        raise ValueError(f'{path.name} lacks ' + ', '.join(missing))
    return out


def helper(stage=HERE, pin_file=None, exe=None):
    """The staged E0HELP.EXE (or `exe`, a new one), checked against the single pin."""
    wanted = pin(pin_file or Path(stage) / 'helper.pin')
    actual = sha(exe or Path(stage) / 'E0HELP.EXE')
    if actual != wanted:
        raise ValueError(f'E0HELP.EXE {actual} differs from helper.pin {wanted}')
    return actual


def guiej(stage=HERE):
    wanted = pin(Path(stage) / 'guiej.sha256')
    actual = sha(Path(stage) / 'GUIEJ.EXE')
    if actual != wanted:
        raise ValueError(f'GUIEJ.EXE {actual} differs from guiej.sha256 {wanted}')
    return actual


def flavour(path):
    data = Path(path).read_bytes()
    if QEMU_FLAVOUR in data and RELEASE_FLAVOUR not in data:
        return 'qemu'
    if RELEASE_FLAVOUR in data and QEMU_FLAVOUR not in data:
        return 'release'
    return 'unknown'


def package_digests(package, unpacked):
    root = install.package_tree(Path(package), Path(unpacked))
    paths = {name: root / rel for name, rel in PAYLOAD.items()}
    missing = [str(p) for p in paths.values() if not p.is_file()]
    if missing:
        raise ValueError('package lacks: ' + ', '.join(missing))
    digests = {name: sha(path) for name, path in paths.items()}
    digests['package'] = sha(package)
    return root, digests, flavour(paths['rdcuxhci.sys'])


def payload(package, unpacked, stage=HERE, pin_file=None, helper_exe=None):
    """Host SHA-256 of the package and its payload, refused unless equal to
    package.pin. The ZIP itself is hashed and compared before anything is
    extracted."""
    pinned = read_package_pin(pin_file or Path(stage) / 'package.pin')
    if sha(package) != pinned['package']:
        raise ValueError('package differs from package.pin: package (refused before extraction)')
    root, digests, kind = package_digests(package, unpacked)
    differ = sorted(n for n in pinned if digests.get(n) != pinned[n])
    if differ:
        raise ValueError('package differs from package.pin: ' + ', '.join(differ))
    digests.update({'e0help.exe': helper(stage, exe=helper_exe), 'guiej.exe': guiej(stage)})
    return root, digests, kind, pinned


def make_package_pin(package, out, scratch):
    _, digests, kind = package_digests(package, scratch)
    lines = [f'{digests[n]}  {n}' for n in ['package', *sorted(PAYLOAD)]]
    Path(out).write_text('\n'.join(lines) + '\n', encoding='ascii')
    return digests, kind


def runnable_legs(package_flavour):
    """Held legs need the QEMU-flavour rdcuxhci.sys."""
    return [leg for leg in LEGS if package_flavour == 'qemu' or leg not in HELD]


def assets(stage=HERE, live=None):
    """Leg C and fixture inputs, checked against the copied x98upg box3 stage
    manifest and, when it is readable, the live one (the keys used must agree)."""
    copied = json.loads((Path(stage) / 'upgrade/source-manifest.json').read_text())['stage']
    live = X98UPG_MANIFEST if live is None else live
    if live and Path(live).is_file():
        current = json.loads(Path(live).read_text())['stage']
    else:
        current = None
    pairs = {f'fixtures/{role}.img': f'fixtures/{role}.img' for role in ('bot', 'uas')}
    pairs['upgrade/98se.qcow2'] = 'seeds/98se.qcow2'
    pairs['upgrade/seed-reference.json'] = 'seeds/98se.json'
    for path in sorted((Path(stage) / 'upgrade/x98').rglob('*')):
        if path.is_file():
            rel = path.relative_to(stage).as_posix()
            pairs[rel] = 'x98/' + path.relative_to(Path(stage) / 'upgrade/x98').as_posix()
    checked = {}
    for path, original in pairs.items():
        if current is not None and current.get(original) != copied.get(original):
            raise ValueError(f'x98upg live manifest changed for {original}: re-copy it')
        digest = sha(Path(stage) / path)
        if digest != copied.get(original):
            raise ValueError(f'x98upg stage receipt differs: {path}')
        checked[path] = digest
    return checked


def text_crlf(path, lines):
    install.text_file(Path(path), lines)


def guest_media(folder, leg, stage=HERE, run_id='dryrun'):
    """What the leg adds to the rig2 medium for the GUI (or upgrade) boot."""
    disk, row, operation, held, upgrade, _ = LEGS[leg]
    phase = 'upgrade-gui' if upgrade else 'gui'
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    for name in ('GUIEJ.EXE', 'GUIRUN.VBS', 'E0HELP.EXE'):
        shutil.copyfile(Path(stage) / name, folder / name)
    if sha(folder / 'E0HELP.EXE') != helper(stage):
        raise ValueError('staged helper differs from helper.pin')
    if sha(folder / 'GUIEJ.EXE') != guiej(stage):
        raise ValueError('staged GUIEJ differs from guiej.sha256')
    if not re.fullmatch(r'[A-Za-z0-9-]{1,32}', run_id):
        raise ValueError('run id must be 1-32 letters, digits or -')
    lines = [disk, row, model(leg), SERIAL[disk], operation, 'held' if held else 'unheld', phase,
             leg, run_id]
    if leg in SECOND:
        disk2, row2 = SECOND[leg]
        lines += [disk2, row2, SERIAL[disk2]]
    elif leg in LATER:
        lines += [SERIAL[d] for d in LATER[leg]] + ['-']
    else:
        lines += ['-', '-', '-']
    text_crlf(folder / 'GUICFG.TXT', lines)
    # rig2 stress workload: E0HELP runs SDRUN.VBS under cscript after its settle.
    text_crlf(folder / 'SDRUN.VBS', [
        'Set sh = CreateObject("WScript.Shell")',
        'd = WScript.Arguments(0)',
        r'WScript.Quit sh.Run("cscript.exe //nologo " & d & ":\GUIRUN.VBS " & d, 0, True)',
    ])
    (folder / 'E0STRESS.FLG').write_bytes(b'')
    (folder / 'E0E9.FLG').write_bytes(b'')
    for old in ('E0POLL.BAT', 'E0POLL.CMD', 'E0RUN.VBS'):
        if (folder / old).exists():
            raise ValueError(f'retired rig file on the medium: {old}')
    return phase


RIGCORE_MANIFEST_SHA256 = '5d42168b672cf036fd2a7aaf7943d240f57950c98c473fa1e922c255fa2d5584'


def rigcore_files(stage):
    vendor = Path(stage) / 'rigcore_vendor'
    manifest = vendor / 'source.json'
    if not pinned_text(manifest, RIGCORE_MANIFEST_SHA256):
        raise ValueError('rigcore source manifest differs from its pin')
    digests = json.loads(manifest.read_text(encoding='ascii'))['vendored']
    files = {'rigcore_vendor/source.json': manifest}
    for name, digest in digests.items():
        source = vendor / name
        if not pinned_text(source, digest):
            raise ValueError(f'rigcore input differs from its pin: {name}')
        files['rigcore_vendor/' + name] = source
    return files


def staging_files(stage=HERE, *, upgrade=False):
    files = list(STAGE_FILES)
    files.extend(sorted(p.relative_to(stage).as_posix() for p in (Path(stage) / 'rig').rglob('*')
                        if p.is_file() and p.suffix.lower() in {'.py', '.bat', '.cmd', '.reg', '.vbs'}))
    files.extend(assets(stage))
    files.append('upgrade/source-manifest.json')
    sources = {name: Path(stage) / name for name in files}
    sources.update(rigcore_files(stage))
    if upgrade:
        from upgrade_source import GUARD_FILES, checked_runner_inputs
        source = X98UPG_MANIFEST.parent / 'stage'
        pinned, _ = checked_runner_inputs(Path(stage), source_kit=X98UPG_MANIFEST.parent)
        # screens.py imports this sibling even though it predates the runner pin.
        plan = 'rig/tests/guests/rig98/rig98_plan.py'
        upstream = json.loads(X98UPG_MANIFEST.read_text(encoding='ascii'))['stage']
        if sha(source / plan) != upstream.get(plan):
            raise ValueError(f'x98upg stage receipt differs: {plan}')
        sources[f'upgrade/x98upg/stage/{plan}'] = source / plan
        for name in pinned:
            if name in GUARD_FILES:
                vendor = GUARD_FILES[name]
                sources[vendor.as_posix()] = Path(stage) / vendor
            else:
                sources[f'upgrade/x98upg/stage/{name}'] = source / name
        sources['upgrade/x98upg/BOX3-STAGE-SHA256.json'] = X98UPG_MANIFEST
    return sources


def remote_destinations(name):
    if not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9_-]*', name):
        raise ValueError('remote stage name must start with a letter or digit and contain only letters, digits, _ or -')
    return {machine: f'{root}/scratch/treefreeze/{name}/stage'
            for machine, root in REMOTE_ROOTS.items()}


def stage_destinations(name, leg):
    destinations = remote_destinations(name)
    if leg is None:
        return destinations
    if leg == 'e-late-cli':
        layout = leg
    elif leg in ('c', *UPGRADE):
        layout = 'c'
    else:
        raise ValueError(f'unsupported leg layout: {leg}')
    return {'remote': remote_destinations(REMOTE_STAGE_NAMES[layout])['remote']}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--package', type=Path)
    parser.add_argument('--out', type=Path)
    legs_c = (*UPGRADE, 'c')
    parser.add_argument('--leg', choices=('e-late-cli', *legs_c),
                        help='stage for local and remote use, or c for both upgrade legs')
    parser.add_argument('--helper', type=Path, help='alternate E0HELP.EXE path, checked against helper.pin')
    parser.add_argument('--package-pin', type=Path)
    parser.add_argument('--make-package-pin', type=Path, metavar='ZIP')
    parser.add_argument('--dry-run', action='store_true')
    args = parser.parse_args()
    is_c = args.leg in legs_c
    pin_file = package_pin_path(UPGRADE[0] if is_c else args.leg)
    if args.package_pin and args.package_pin.resolve() != pin_file:
        parser.error(f'--package-pin must select {pin_file.name} for this leg selection')
    if args.make_package_pin:
        if not args.package_pin:
            parser.error(f'--make-package-pin requires --package-pin {pin_file.name}')
        if args.package or args.out or args.helper or args.dry_run:
            parser.error('--make-package-pin cannot be combined with staging options')
        with tempfile.TemporaryDirectory(dir=HERE, prefix='.pin-') as scratch:
            new_pin = Path(scratch) / pin_file.name
            digests, kind = make_package_pin(args.make_package_pin, new_pin,
                                             Path(scratch) / 'unpacked')
            new_pin.replace(pin_file)
        print(f'package pin written: {pin_file} (package {digests["package"]}, flavour {kind})')
        return 0
    if args.leg and not args.out and not args.dry_run:
        args.out = (LOCAL_STAGE_C if is_c else LOCAL_STAGE).parent
    if not args.package or not args.out:
        parser.error('--package and --out are required')
    out = args.out.resolve()
    if HERE not in out.parents or out.exists():
        parser.error('--out must be a new directory inside this rig')
    try:
        destinations = stage_destinations(out.name, args.leg)
    except ValueError as exc:
        parser.error(str(exc))
    if not args.package.is_file() or args.package.suffix.lower() != '.zip':
        parser.error('--package must name a zip')
    if args.helper and sha(args.helper) != pin():
        parser.error(f'--helper {sha(args.helper)} differs from helper.pin {pin()}')
    with tempfile.TemporaryDirectory(dir=HERE, prefix='.precheck-') as precheck:
        # refuse before writing anything; a new --helper is the one checked
        _, _, kind, _ = payload(args.package, Path(precheck), HERE, pin_file, args.helper)
        if is_c and kind != 'qemu':
            parser.error('leg C requires the QEMU package')
    files = staging_files(upgrade=is_c)
    if args.dry_run:
        # Exercise both copy and manifest verification in a temporary kit.
        with tempfile.TemporaryDirectory(dir=HERE, prefix='.dry-run-') as scratch:
            build_kit(Path(scratch), out, files, pin_file, args, is_c, destinations)
    else:
        out.mkdir()
        build_kit(out, out, files, pin_file, args, is_c, destinations)
    return 0


def build_kit(out, display, files, pin_file, args, is_c, destinations):
    local = out / 'stage'
    local.mkdir()
    for name, source in files.items():
        target = local / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, target)
    rigcore_files(local)
    shutil.copyfile(pin_file, local / pin_file.name)
    if args.helper:
        shutil.copyfile(args.helper, local / 'E0HELP.EXE')
    staged_helper = helper(local)
    package = local / 'candidate.zip'
    shutil.copyfile(args.package, package)
    with tempfile.TemporaryDirectory(dir=out, prefix='.verify-') as scratch:
        _, digests, kind, _ = payload(package, Path(scratch), local, local / pin_file.name)
    legs = list(UPGRADE) if is_c else [leg for leg in runnable_legs(kind) if leg not in UPGRADE]
    layouts = legs if args.leg in (None, 'c') else [args.leg]
    for leg in layouts:
        guest_media(out / 'guest-media' / leg, leg, local)
    manifest = {p.relative_to(local).as_posix(): sha(p) for p in sorted(local.rglob('*')) if p.is_file()}
    (out / 'stage-sha256.json').write_text(json.dumps(manifest, indent=2, sort_keys=True) + '\n')
    (out / 'payload-sha256.json').write_text(json.dumps(dict(digests, flavour=kind), indent=2,
                                                         sort_keys=True) + '\n')
    print(f'{"DRY RUN" if args.dry_run else "STAGED LOCALLY"}: {display}')
    print(f'stage files {len(manifest)}; guest media layouts {len(layouts)}')
    if args.leg:
        local_stage = LOCAL_STAGE_C if is_c else LOCAL_STAGE
        print(f'local destination {local_stage.as_posix()}')
    for name in ('package', 'rdcuxhci.sys', 'rdcutr32.exe', 'rdcuinst.exe', 'rdcuas.sys', 'rdcuasio.pdr', 'rdcumsc.sys',
                 'rdcumsio.pdr', 'guiej.exe', 'e0help.exe'):
        print(f'  {name:13} {digests[name]}')
    print(f'package pin   {pin_file.name}: every payload digest matches')
    print(f'helper pin    {pin()} (staged helper {staged_helper}: match)')
    print(f'rdcuxhci.sys flavour: {kind}')
    print('runnable legs: ' + ' '.join(legs))
    if kind != 'qemu':
        print('held legs skipped: the package is not the QEMU (test) flavour, so leg B reads '
              'only the unheld case')
    for machine, destination in destinations.items():
        print(f'{machine} destination {destination}')
    print('zero processes launched, zero jobs submitted')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
