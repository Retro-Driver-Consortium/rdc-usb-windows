"""Build and check the OSR2 fault probe using the installer probe toolchain."""

import argparse
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from evidence import FAULT, GUESTS

sys.path.insert(0, str(GUESTS / 'installer'))
from build_rdcuext import E, compile_probe

IMPORTS = {
    'ADVAPI32.DLL': {'RegCloseKey', 'RegCreateKeyExA', 'RegDeleteValueA', 'RegOpenKeyExA',
                     'RegQueryValueExA', 'RegSetValueExA'},
    'KERNEL32.DLL': {'CloseHandle', 'CreateFileA', 'ExitProcess', 'GetCommandLineA',
                     'GetDriveTypeA', 'GetLogicalDrives', 'ReadFile', 'SetErrorMode', 'Sleep', 'WriteFile'},
}


def build(kit, out, source, image):
    compile_probe(kit, out, [
        '/Os', '/Zl', '/DFAULT_VALUE=0x%08xUL' % FAULT, '/Fe' + image, str(HERE / source),
        '/link', '/nodefaultlib', '/entry:start@0', '/subsystem:console,4.0',
        'advapi32.lib', 'kernel32.lib',
    ])


def check_fixture(kit, out):
    with TemporaryDirectory(dir=out) as tmp:
        work = Path(tmp)
        build(kit, work, 'test_w95_fault.c', 'TEST95F.EXE')
        cmd = [str(work / 'TEST95F.EXE')]
        step = work / 'STEP.OK'
        subprocess.run([*cmd, 'settle'], cwd=work, check=True)
        if step.read_bytes() != b'OK\r\n':
            raise ValueError('settle fixture did not acknowledge completion')
        step.unlink()
        seed = b'Split211' * 257
        (work / 'TESTDATA.BIN').write_bytes(seed)
        (work / 'D.BIN').write_bytes(seed[:-1])
        rejected = subprocess.run([*cmd, 'base'], cwd=work).returncode
        if rejected != 1 or (work / 'VOL.BAT').exists() or step.exists():
            raise ValueError('base fixture failed, exit %d' % rejected)
        (work / 'Q.BIN').write_bytes(seed)
        subprocess.run([*cmd, 'post'], cwd=work, check=True)
        if (work / 'VOL.BAT').read_bytes() != b'@set S=Q\r\n':
            raise ValueError('volume probe did not return the reassigned letter')
        if step.read_bytes() != b'OK\r\n':
            raise ValueError('post fixture did not acknowledge completion')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--msvc6', required=True, type=Path)
    parser.add_argument('--out', required=True, type=Path)
    args = parser.parse_args()
    kit, out = args.msvc6.resolve(), args.out.resolve()
    image = out / 'RDCU95F.EXE'
    build(kit, out, 'w95_fault.c', image.name)
    actual = {module: set(names) for module, names in E.W.pe_imports(str(image)).items()}
    if actual != IMPORTS:
        raise ValueError('unexpected probe imports: %r' % actual)
    if subprocess.run([str(image)], cwd=out).returncode != 2:
        raise ValueError('probe command validation failed')
    check_fixture(kit, out)
    print('RDCU95F.EXE imports, command dispatch, registry, volume and timer fixtures passed')


if __name__ == '__main__':
    main()
