
"""Validate queued inputs and prepare a private copy of the candidate."""
import hashlib
import json
from pathlib import Path, PurePosixPath
import shutil
import zipfile

import qemuguest as q


def read_json(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))


def package(stage, work, result):
    source = stage / 'inputs' / 'candidate.zip'
    metadata = read_json(stage / 'inputs' / 'inputs.json')
    candidate = metadata['candidate']
    expected = candidate['sha256']
    zip_sha = candidate.get('zip_sha256', expected)
    actual = q.sha256_file(source)
    result['steps']['staged_zip_sha256'] = actual
    if actual != zip_sha:
        raise ValueError('staged candidate ZIP hash differs from inputs.json')
    if zip_sha != expected:
        digest = hashlib.sha256()
        with zipfile.ZipFile(source) as archive:
            for entry in sorted(archive.infolist(), key=lambda item: item.filename):
                if entry.is_dir():
                    continue
                with archive.open(entry) as file:
                    member_hash = hashlib.file_digest(file, 'sha256').hexdigest()
                digest.update(f'{entry.filename}\0{member_hash}\n'.encode('utf-8'))
        if digest.hexdigest() != expected:
            raise ValueError('staged candidate folder listing differs from inputs.json')
        result['steps']['candidate_listing_sha256'] = expected
    result['candidate_sha256'] = actual
    previous = metadata.get('previous')
    if previous:
        prior = q.sha256_file(stage / 'inputs' / 'previous.zip')
        if prior != previous['sha256']:
            raise ValueError('staged previous ZIP hash differs from inputs.json')
        result['previous_sha256'] = prior
    unpacked = work / 'unpacked'
    with zipfile.ZipFile(source) as archive:
        names = set()
        for entry in archive.infolist():
            path = PurePosixPath(entry.filename)
            name = str(path).casefold()
            if (path.is_absolute() or not path.parts or name in names
                    or any(part in ('..', '.') or part.rstrip(' .') != part for part in path.parts)
                    or any(char in entry.filename for char in '\\:*?"<>|')):
                raise ValueError('unsafe or duplicate candidate entry: ' + entry.filename)
            names.add(name)
        archive.extractall(unpacked)
    roots = [root for root in (unpacked, *unpacked.iterdir()) if (root / 'SETUP.EXE').is_file()]
    if len(roots) != 1:
        raise ValueError('expected one release-layout package root containing SETUP.EXE')
    return roots[0]


def preflight(root, leg, args, result):
    family = '98-me' if leg['os'] in ('98se', 'me') else 'nt-x86'
    controller = 'rdcu' + leg['controller']
    needed = ['SETUP.EXE', 'TOOLS/RDCUINST/RDCUINST.EXE', 'TOOLS/RDCUTREE/RDCUTR32.EXE',
              f'{family}/{controller}.sys', f'{family}/{controller}.inf']
    if leg.get('bulk_only'):
        needed += [f'{family}/{name}' for name in ('rdcumsc.inf', 'rdcumsc.sys', 'rdcumsio.inf', 'rdcumsio.pdr')]
    elif leg['controller'] == 'xhci' or leg.get('uas_surprise') or leg.get('storage_stall'):
        needed += [f'{family}/rdcuas.{suffix}' for suffix in ('inf', 'sys')]
        if family == '98-me':
            needed += [f'{family}/rdcuasio.{suffix}' for suffix in ('inf', 'pdr')]
    for name in needed:
        if not (root / name).is_file() or not (root / name).stat().st_size:
            raise ValueError('candidate is missing ' + name)
    if leg['id'] == 'xp-load' and (root / 'nt-x86/rdcuhlpr.sys').is_file():
        needed.append('nt-x86/rdcuhlpr.sys')
    overrides = {}
    rewritten = {}
    for name, source in (('rdcuxhci.sys', args.sys), ('rdcuehci.sys', args.ehci_sys)):
        if source:
            overrides[name] = q.sha256_file(source)
            targets = list(root.rglob(name))
            if not targets:
                raise ValueError('override has no matching payload: ' + name)
            for dest in targets:
                shutil.copyfile(source, dest)
                rewritten[dest.relative_to(root).as_posix().casefold()] = overrides[name]
    if overrides:
        result['driver_override'] = next(iter(overrides.values()))
        result['driver_overrides'] = overrides
        inventory = root / 'SHA256.TXT'
        if inventory.is_file():
            lines = inventory.read_text(encoding='ascii').splitlines()
            for i, line in enumerate(lines):
                digest, sep, path = line.partition('  ')
                key = path.replace('\\', '/').casefold()
                if sep and len(digest) == 64 and key in rewritten:
                    lines[i] = rewritten[key] + sep + path
            inventory.write_text('\n'.join(lines) + '\n', encoding='ascii', newline='\r\n')
    result['steps']['payload'] = {name: q.sha256_file(root / name) for name in needed}
