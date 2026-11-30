"""Build RDCUEXT with MSVC 6 and check each target's permitted imports.

Take the shared compiler slot before invoking this command. --out is a scratch
folder. The legacy form is for Windows 95; --variant nt adds the direct NT I/O
probe and its NT-only imports. No guest is started by this command.
"""
import argparse
import csv
import os
from pathlib import Path
import subprocess
import old_external as E

HERE = Path(__file__).resolve().parent


def allowed(variant):
    path = HERE / 'guest' / ('rdcuext-' + variant + '.imports')
    return {line.strip() for line in path.read_text(encoding='ascii').splitlines()
            if line.strip() and not line.startswith('#')}


def check_target_exports(variant):
    table = HERE.parents[2] / 'docs/gap-analysis/user-exports.csv'
    with table.open(encoding='ascii', newline='') as source:
        rows = {(row['module'].upper(), row['name']): row for row in csv.DictReader(source)}
    targets = ['95 RTM', '95 OSR2'] if variant == 'legacy' else ['NT 4.0 SP1']
    missing = []
    for item in sorted(allowed(variant)):
        module, name = item.split('!', 1)
        row = rows.get((module.upper(), name), {})
        for target in targets:
            if not row.get(target) or row[target] == 'missing':
                missing.append(item + ' on ' + target)
    if missing:
        raise ValueError('unanswered user imports: ' + ', '.join(missing))


def check_imports(image, variant):
    check_target_exports(variant)
    imports = E.W.pe_imports(str(image))
    actual = {module + '!' + name for module, names in imports.items() for name in names}
    extra = actual - allowed(variant)
    if not actual or extra:
        raise ValueError('unpermitted imports: ' + ', '.join(sorted(extra)))
    return len(actual)


def compile_probe(kit, work, args):
    vc = kit / 'VC98'
    compiler = vc / 'Bin' / 'cl.exe'
    if not compiler.is_file():
        raise ValueError('MSVC 6 compiler not found')
    work.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ)
    env['PATH'] = str(vc / 'Bin') + os.pathsep + str(kit / 'Common/MSDev98/Bin') + os.pathsep + env.get('PATH', '')
    env['INCLUDE'] = str(vc / 'Include')
    env['LIB'] = str(vc / 'Lib')
    subprocess.run([str(compiler), '/nologo', '/W3', '/WX', *args], cwd=work, env=env, check=True)


def build(kit, out, variant):
    work = out / variant
    image = work / 'RDCUEXT.EXE'
    if image.exists():
        image.unlink()
    args = ['/MT', '/FeRDCUEXT.EXE']
    if variant == 'nt':
        args += ['/DEXT_NT_DIRECT']
    args += [str(HERE / 'guest/rdcuext.c'), '/link', '/subsystem:console,4.0', 'kernel32.lib']
    compile_probe(kit, work, args)
    count = check_imports(image, variant)
    for mode in ([], ['invalid']):
        if subprocess.run([str(image)] + mode, capture_output=True).returncode != 2:
            raise ValueError('probe command validation failed')
    print('%s: built, %d permitted imports, command checks passed' % (variant, count))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--msvc6', required=True)
    p.add_argument('--out', required=True)
    p.add_argument('--variant', choices=['both', 'legacy', 'nt'], default='both')
    a = p.parse_args()
    for variant in (('legacy', 'nt') if a.variant == 'both' else (a.variant,)):
        build(Path(a.msvc6).resolve(), Path(a.out).resolve(), variant)
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
