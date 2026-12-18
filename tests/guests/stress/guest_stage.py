
"""Build the media batches for Windows 98 SE and XP."""
from pathlib import Path
import random
import shutil

import load_disk
import qemuguest as q

HERE = Path(__file__).resolve().parent
HELPER_SHA256 = '6997cc438f4a3b484c64a92d85576e2eb092344ba2adfc0d8d6da7a53bce873f'
HELPER_RECEIPT = 'E0 HELPER SHA256 ' + HELPER_SHA256
GUESTS_LOG_REG = next(path / 'logs/guest/LDV.REG' for path in
                     (HERE.parent / 'guests', HERE.parent) if (path / 'qemuguest.py').is_file())
ID_FILES = {'S1': 'SD1.ID', 'S2': 'SD2.ID', 'S3': 'SD3.ID', 'UAS': 'SDU.ID', 'LOADBOT': 'SDB.ID'}


def batch_file(path, lines):
    path.write_bytes(('\r\n'.join(lines) + '\r\n').encode('ascii'))


def pause(old, seconds):
    return (f'choice /c:x /t:x,{seconds} /n >NUL' if old
            else f'ping -n {seconds + 1} 127.0.0.1 >NUL')


def off(old):
    return 'rundll32.exe shell32.dll,SHExitWindowsEx 5' if old else 'shutdown -s -f -t 0'


def cd_marker(old):
    if old:
        return [r'for %%d in (D E F G H I J K L M) do if exist %%d:\WIN98\PRECOPY1.CAB echo E0 CD %%d>COM1']
    return []


CRASH_CONTROL = r'HKLM\SYSTEM\CurrentControlSet\Control\CrashControl'
MEMORY = r'HKLM\SYSTEM\CurrentControlSet\Control\Session Manager\Memory Management'
# A complete dump of the 1 GiB guest needs a paging file of RAM + 1 MiB on C:.
PAGING_FILES = r'C:\pagefile.sys 1536 1536'
VERIFIED = ('rdcuehci.sys', 'rdcuxhci.sys')
# XP's standard checks: special pool 0x1, force IRQL checking 0x2, pool
# tracking 0x8, I/O verification 0x10, deadlock detection 0x20 and DMA
# verification 0x80 = 0xBB (0x100 and 0x800, in 7's 0x9BB, start with Vista).
# Windows 2000's verifier reads /flags as decimal ("/flags 0x1B" stored level 0,
# xHCI98 docs/contributing/runs/run-26.md), so decimal goes first and the
# hexadecimal form is tried only when the level read back is not 0xbb.
VERIFY_FLAGS = 0xBB
DUMP_NAMES = (('MEMORY.DMP', r'%SystemRoot%\MEMORY.DMP'), ('Minidump', r'%SystemRoot%\Minidump\*.dmp'))


def crash_control_lines():
    """Complete dump, kept stop screen, applied at the next boot."""
    values = [('CrashDumpEnabled', 'REG_DWORD', '1'), ('AutoReboot', 'REG_DWORD', '0'),
              ('Overwrite', 'REG_DWORD', '1'), ('LogEvent', 'REG_DWORD', '1'),
              ('SendAlert', 'REG_DWORD', '0'),
              ('DumpFile', 'REG_EXPAND_SZ', r'%%SystemRoot%%\MEMORY.DMP'),
              ('MinidumpDir', 'REG_EXPAND_SZ', r'%%SystemRoot%%\Minidump')]
    lines = ['set CRASH_RC=0', r'echo crash control>C:\E0\CRASH.OUT']
    # No dump from before the measured boot may be mistaken for its own.
    for _, path in DUMP_NAMES:
        lines += [rf'if exist {path} del /f /q {path} >>C:\E0\CRASH.OUT 2>&1',
                  rf'if exist {path} set CRASH_RC=1']
    for name, kind, data in values:
        lines += [rf'reg add "{CRASH_CONTROL}" /v {name} /t {kind} /d "{data}" /f >>C:\E0\CRASH.OUT 2>&1',
                  'if errorlevel 1 set CRASH_RC=1']
    lines += [rf'reg add "{MEMORY}" /v PagingFiles /t REG_MULTI_SZ /d "{PAGING_FILES}" /f >>C:\E0\CRASH.OUT 2>&1',
              'if errorlevel 1 set CRASH_RC=1',
              rf'reg query "{CRASH_CONTROL}" >>C:\E0\CRASH.OUT 2>&1',
              rf'reg query "{MEMORY}" /v PagingFiles >>C:\E0\CRASH.OUT 2>&1',
              'echo E0 EXIT crash-control %CRASH_RC% >COM1',
              r'call %FD%:\E0SEND.BAT crash-control C:\E0\CRASH.OUT']
    return lines


def verifier_lines():
    """Driver Verifier's XP standard checks on both controller drivers from the next boot."""
    drivers = ' '.join(VERIFIED)
    query = f'reg query "{MEMORY}" /v'
    return [
        rf'verifier /flags {VERIFY_FLAGS} /driver {drivers} >C:\E0\VERIFY.OUT 2>&1',
        f'echo E0 VERIFIER flags {VERIFY_FLAGS} exit %ERRORLEVEL% >COM1',
        f'{query} VerifyDriverLevel 2>NUL | find /i "{VERIFY_FLAGS:#x}" >NUL',
        'if not errorlevel 1 goto vset',
        rf'verifier /flags {VERIFY_FLAGS:#x} /driver {drivers} >>C:\E0\VERIFY.OUT 2>&1',
        f'echo E0 VERIFIER flags {VERIFY_FLAGS:#x} exit %ERRORLEVEL% >COM1',
        ':vset',
        'set VERIFY_RC=0',
        *[line for name in VERIFIED for line in (
            f'{query} VerifyDrivers 2>NUL | find /i "{name}" >NUL', 'if errorlevel 1 set VERIFY_RC=1')],
        f'{query} VerifyDriverLevel 2>NUL | find /i "{VERIFY_FLAGS:#x}" >NUL',
        'if errorlevel 1 set VERIFY_RC=1',
        # The host judge reads these exact values from the forwarded log.
        rf'{query} VerifyDrivers >>C:\E0\VERIFY.OUT 2>&1',
        rf'{query} VerifyDriverLevel >>C:\E0\VERIFY.OUT 2>&1',
        'echo E0 EXIT verifier %VERIFY_RC% >COM1',
        r'call %FD%:\E0SEND.BAT verifier C:\E0\VERIFY.OUT',
    ]


def install_batch(old, controller, leg=None):
    leg = leg or {}
    run = r'cscript //nologo %FD%:\USBREAD.VBS '
    send = r'call %FD%:\E0SEND.BAT '
    lines = ['@echo off', 'set FD=%1', *cd_marker(old),
             *([] if old else [r'if exist C:\E0\TREEGO del C:\E0\TREEGO']),
             'echo E0 WANT quiet>COM1', pause(old, 45),
             r'if exist %FD%:\HCDPERF.REG regedit /s %FD%:\HCDPERF.REG',
             run + r'install %FD% >C:\E0\I.OUT',
             *[f'if errorlevel {n} goto rc{n}' for n in (6, 5, 4, 3, 2, 1)], 'goto rc0']
    for n in range(7):
        lines += [f':rc{n}', f'echo E0 EXIT install {n} >COM1', 'goto saved']
    lines += [':saved', send + r'install-log C:\E0\I.LOG']
    if controller == 'ehci' and not old and leg.get('variant') != 'inbox':
        # XP keeps its inbox EHCI unless the candidate INF is explicitly selected.
        lines += [
            r'%FD%:\RDCUDEV.EXE havedisk %FD%:\PKG\nt-x86\rdcuehci.inf "PCI\VEN_8086&DEV_24CD" >C:\E0\EHCI.OUT 2>&1',
            r'set EHCI_RC=%ERRORLEVEL%',
            r'echo E0 EXIT ehci-havedisk %EHCI_RC% >COM1',
            send + r'ehci-havedisk C:\E0\EHCI.OUT',
        ]
    if leg.get('crash_dump') and not old:
        lines += crash_control_lines()
    if leg.get('variant') == 'verifier' and not old:
        lines += verifier_lines()
    return lines + ['echo E0 USBREAD END>COM1', 'echo E0 POWEROFF>COM1', off(old)]


def ehci_tool(settings):
    tool = settings.get('tools', {}).get('rdcudev-x86')
    if not tool or not Path(tool).is_file():
        raise ValueError('site.json tools.rdcudev-x86 must name the x86 RDCUDEV.EXE')
    return tool


def xp_capture_batch():
    return [
        '@echo off',
        r'if "%1"=="failure" goto failure',
        r'call :mount >C:\E0\XPDBEFO.TXT 2>&1',
        'exit /b',
        ':failure',
        r'call :devices >C:\E0\XPDFAIL.TXT 2>&1',
        'exit /b',
        ':devices',
        'call :mount',
        r'"%~dp0RDCUDEV.EXE" tree',
        'echo tree exit=%ERRORLEVEL%',
        r'for %%p in (USB\ USBSTOR\ STORAGE\Volume) do "%~dp0RDCUDEV.EXE" show %%p',
        r'for %%s in (rdcuxhci rdcuas rdcuhlpr USBSTOR usbhub) do "%~dp0RDCUDEV.EXE" svc %%s',
        'exit /b',
        ':mount',
        'echo %DATE% %TIME% mountvol',
        'mountvol',
        'echo mountvol exit=%ERRORLEVEL%',
        'fsutil fsinfo drives',
        'echo fsutil exit=%ERRORLEVEL%',
        'exit /b',
    ]


def stage_helper(medium, settings):
    tools = settings.get('tools', {})
    if tools.get('e0help-sha256', HELPER_SHA256).lower() != HELPER_SHA256:
        raise ValueError('site.json tools.e0help-sha256 differs from the suite pin')
    for key, leaf in (('e0help', 'E0HELP.EXE'), ('e0hash', 'E0HASH.EXE')):
        source = tools.get(key)
        if not source or not Path(source).is_file():
            raise ValueError(f'site.json tools.{key} must name {leaf}')
        target = medium / leaf
        shutil.copyfile(source, target)
        if key == 'e0help' and q.sha256_file(target) != HELPER_SHA256:
            raise ValueError('staged E0HELP.EXE failed its SHA-256 check')
    batch_file(medium / 'E0HELP.SHA', [HELPER_SHA256])


def boot_receipts(leg):
    """Write measured boot receipts to stdout for SDRUN's helper journal."""
    lines = []
    if leg.get('crash_dump'):
        lines += ['echo E0 LOG-BEGIN crash-control-boot',
                  rf'reg query "{CRASH_CONTROL}"',
                  r'dir /a C:\pagefile.sys',
                  'echo.',
                  'echo E0 LOG-END crash-control-boot']
        for name, path in DUMP_NAMES:
            lines += ['set DUMPS=absent', f'if exist {path} set DUMPS=present',
                      f'echo E0 DUMP INVENTORY {name} %DUMPS%']
    if leg.get('variant') == 'verifier':
        lines += ['echo E0 LOG-BEGIN verifier-boot', 'verifier /query',
                  'echo.', 'echo E0 LOG-END verifier-boot']
    return ['@echo off', *lines] if lines else []


def tool_sources(args):
    tools = args.settings.get('tools', {})
    name = 'UASLOAD.EXE' if args.load else 'TREELEG.EXE'
    key = 'uasload-xp-capture' if args.leg == 'xp-load' else Path(name).stem.lower()
    helper = tools.get(key)
    if not helper or not Path(helper).is_file():
        raise ValueError(f'site.json tools.{key} must name the built {name}')
    cdm_dir = None
    if args.load and args.old:
        cdm = Path(tools['cdm'])
        executable = cdm / 'DiskMark9x.exe' if cdm.is_dir() else cdm
        if executable.name.lower() != 'diskmark9x.exe' or not executable.is_file():
            raise ValueError('tools.cdm must name DiskMark9x.exe or its folder')
        cdm_dir = executable.parent
    return name, helper, cdm_dir


def tree_tool(settings):
    tool = settings.get('tools', {}).get('treeleg')
    if not tool or not Path(tool).is_file():
        raise ValueError('site.json tools.treeleg must name the built TREELEG.EXE')
    return tool


def xp_ready_tool(settings):
    tools = settings.get('tools', {})
    tool = tools.get('sdready')
    if not tool or not Path(tool).is_file():
        raise ValueError('site.json tools.sdready must name the built SDREADY.EXE')
    return tool


def dirty_tool(settings):
    tool = settings.get('tools', {}).get('sddirty')
    return tool if tool and Path(tool).is_file() else None


STALL_SEED_SIZE = 2 << 20
STALL_READ_SIZE = 192 << 10
# The builder allocates the root, SDSTALL.ID and FROMSTK.BIN ahead of STALLRD.BIN.
STALL_READ_LBA = load_disk.DATA_START + 2 * load_disk.SPC + STALL_SEED_SIZE // load_disk.SECTOR
STALL_READ_LBAS = range(STALL_READ_LBA, STALL_READ_LBA + STALL_READ_SIZE // load_disk.SECTOR)
STALL_COMPARE_LIMIT = 720


def stall_device(leg):
    if leg.get('storage_stall'):
        return 'BOTSTALL' if leg.get('bulk_only') else 'UAS'
    return None


def stress_disks(args):
    if stall := stall_device(args.leg_row):
        return [stall]
    if args.load:
        return ['UAS', 'LOADBOT']
    return ['S1', 'S2', 'S3'] + (['UAS'] if args.uas else [])


def sd_config(args):
    """SDCFG.TXT: controller, steps, cycles, guest, binding and optional UAS removal mode."""
    inbox = args.variant == 'inbox'
    row = getattr(args, 'leg_row', {})
    if row.get('uas_surprise') or row.get('storage_stall'):
        steps = '3'
    elif args.load:
        steps = '8,9'
    elif inbox:
        # Tree reports and the controller restart need the candidate driver.
        steps = '1,2,4'
    else:
        steps = '1,2,4,5,6' if args.sleg == 'ehci' else '1,2,3,4,5,6'
    config = [args.sleg, steps, '6', args.guest, 'inbox' if inbox else 'candidate']
    if getattr(args, 'capture_uas', False):
        config.append('capture-uas')
    if row.get('uas_surprise'):
        config.append('surprise-uas')
    if row.get('storage_stall'):
        config.append('stall-bot' if row.get('bulk_only') else 'stall-uas')
        config.append('capture-driver-log')
    if inbox and row.get('uas_surprise'):
        config.append('capture-driver-log')
    if args.variant == 'clean-load':
        config.append('safe-remove-uas')
    if args.leg == '98se-load':
        config.append('sample-dirty-uas')
    if args.load:
        config.append(str(args.leg_row['load_minutes'] * 60))
    return config


def stage_stress(reading):
    args = reading.a
    medium = Path(reading.medium)
    name, helper, cdm_dir = tool_sources(args)
    shutil.copyfile(helper, medium / name)
    if args.leg == '98se-load' or args.leg_row.get('uas_surprise'):
        if not args.load:
            helper = args.settings.get('tools', {}).get('uasload')
            shutil.copyfile(helper, medium / 'UASLOAD.EXE')
        # COMMAND.COM reports the asynchronous pass exit without WSH Exec.
        batch_file(medium / 'SDPULL.BAT', [
            '@echo off',
            r'%1UASLOAD.EXE %2 100 both C:\E0\PULL.LOG',
            'if errorlevel 2 goto failed',
            'if errorlevel 1 goto interrupted',
            r'echo complete>C:\E0\PULL.TMP',
            'goto publish',
            ':interrupted',
            r'echo interrupted>C:\E0\PULL.TMP',
            'goto publish',
            ':failed',
            r'echo failed>C:\E0\PULL.TMP',
            ':publish',
            r'ren C:\E0\PULL.TMP PULL.DON',
        ])
        if probe := dirty_tool(args.settings):
            shutil.copyfile(probe, medium / 'SDDIRTY.EXE')
    if args.leg_row.get('storage_stall'):
        # CTTY restores the DOS session's console after E0HELP redirected cscript.
        batch_file(medium / 'SDSTALL.BAT', [
            '@echo off',
            'ctty con',
            'echo STALL CONSOLE READY',
            'choice /c:tx /n /t:t,30',
            'if errorlevel 3 goto timeout',
            'if not errorlevel 2 goto timeout',
            r'echo x>C:\E0\STALL.KTM',
            r'ren C:\E0\STALL.KTM STALL.KEY',
            'echo STALL WAITING FOR THROTTLE',
            *(['choice /c:tg /n /t:t,90 >nul',
               'if errorlevel 3 goto nogo',
               'if errorlevel 2 goto read'] * 2),
            ':nogo',
            r'echo timeout>C:\E0\START.TMP',
            r'ren C:\E0\START.TMP STALL.RUN',
            'goto end',
            ':timeout',
            r'echo timeout>C:\E0\STALL.KTM',
            r'ren C:\E0\STALL.KTM STALL.KEY',
            'goto end',
            ':read',
            r'echo g>C:\E0\START.TMP',
            r'ren C:\E0\START.TMP STALL.RUN',
            r'copy %1:\STALLRD.BIN C:\E0\STALLRD.BIN',
            r'if not exist C:\E0\STALLRD.BIN goto failed',
            r'echo complete>C:\E0\STALL.TMP',
            'goto done',
            ':failed',
            r'echo failed>C:\E0\STALL.TMP',
            ':done',
            'echo STALL COPY ENDED',
            'echo STALL WAITING FOR RELEASE',
            r'ren C:\E0\STALL.TMP STALL.DON',
            *(['choice /c:tu /n /t:t,90 >nul',
               'if errorlevel 3 goto end',
               'if errorlevel 2 goto released'] * 3),
            'goto end',
            ':released',
            r'echo u>C:\E0\REL.TMP',
            r'ren C:\E0\REL.TMP STALL.REL',
            ':end',
        ])
        batch_file(medium / 'SDPROBE.BAT', [
            '@echo off',
            'set SDLETTER=%1',
            'if "%3"=="D" goto probe',
            'set SDWAIT=x',
            ':detach',
            r'if not exist %1:\%2 goto gone',
            'if "%SDWAIT%"=="' + 'x' * 30 + '" goto done',
            'choice /c:t /n /t:t,3 <con >nul',
            'set SDWAIT=%SDWAIT%x',
            'goto detach',
            ':gone',
            r'echo gone>C:\E0\PROBER.GON',
            'set SDWAIT=x',
            ':attach',
            'set SDLETTER=',
            # After detach the volume can get a different letter.
            r'for %%d in (D E F G H I J K L M N O P Q R S T U V W X Y Z) do if exist %%d:\%2 set SDLETTER=%%d',
            'if not "%SDLETTER%"=="" goto found',
            'if "%SDWAIT%"=="' + 'x' * 30 + '" goto done',
            'choice /c:t /n /t:t,3 <con >nul',
            'set SDWAIT=%SDWAIT%x',
            'goto attach',
            ':found',
            r'echo found>C:\E0\PROBER.UP',
            ':probe',
            r'echo drive=%SDLETTER%>C:\E0\PROBE%3.OUT',
            r'dir %SDLETTER%:\%2 >>C:\E0\PROBE%3.OUT',
            r'copy %SDLETTER%:\%2 C:\E0\PROBE%3.ID >>C:\E0\PROBE%3.OUT',
            ':done',
            r'echo done>C:\E0\PROBE%3.TMP',
            r'ren C:\E0\PROBE%3.TMP PROBE%3.DON',
        ])
    if args.variant == 'clean-load':
        shutil.copyfile(tree_tool(args.settings), medium / 'TREELEG.EXE')
    if ((args.variant == 'inbox' and args.leg_row.get('uas_surprise')) or args.leg_row.get('storage_stall')):
        shutil.copyfile(args.settings['tools']['dbgview'], medium / 'DBGVIEW.EXE')
        shutil.copyfile(GUESTS_LOG_REG, medium / 'LDV.REG')
    if args.guest == 'xp':
        shutil.copyfile(xp_ready_tool(args.settings), medium / 'SDREADY.EXE')
    if args.leg == 'xp-load':
        shutil.copyfile(ehci_tool(args.settings), medium / 'RDCUDEV.EXE')
        batch_file(medium / 'XPCAPT.CMD', xp_capture_batch())
    if cdm_dir:
        shutil.copytree(cdm_dir, medium / 'CDM')
    for name in ('SDRUN.VBS', 'HUBREAD.VBS'):
        shutil.copyfile(HERE / 'guest' / name, medium / name)
    suffix = 'BAT' if args.old else 'CMD'
    batch_file(medium / 'SDCFG.TXT', sd_config(args))
    if lines := boot_receipts(args.leg_row):
        batch_file(medium / 'SDBOOT.CMD', lines)
    (medium / f'E0LEG.{suffix}').unlink(missing_ok=True)
    (medium / 'E0STRESS.FLG').touch()
    if args.old:
        (medium / 'E0E9.FLG').touch()

    rng = random.Random(0x5D17)
    data = medium / 'E0DATA'
    data.mkdir()
    for name, size in [('SD3.BIN', 3 << 20), ('FROMSTK.BIN', STALL_SEED_SIZE)] + (
            [('STALLRD.BIN', STALL_READ_SIZE)] if args.leg_row.get('storage_stall') else []):
        (data / name).write_bytes(rng.randbytes(size))
    seed = (data / 'FROMSTK.BIN').read_bytes()
    for dev in stress_disks(args):
        image = Path(args.scratch, dev.lower() + '.qcow2')
        stalled = dev == stall_device(args.leg_row)
        id_file, identity = ('SDSTALL.ID', 'STALL') if stalled else (ID_FILES[dev], dev)
        contents = {id_file: (identity + '\r\n').encode('ascii'), 'FROMSTK.BIN': seed}
        if stalled:
            contents['STALLRD.BIN'] = (data / 'STALLRD.BIN').read_bytes()
            (data / id_file).write_bytes(contents[id_file])
        if args.load or stalled or (dev == 'UAS' and args.leg_row.get('uas_surprise')):
            load_disk.create(reading.qimg, image, contents)
        else:
            source = Path(args.scratch, 'source-' + dev.lower())
            source.mkdir()
            for leaf, body in contents.items():
                (source / leaf).write_bytes(body)
            q.make_fat_image(reading.qimg, source, str(image))
        reading.sticks[dev] = image
