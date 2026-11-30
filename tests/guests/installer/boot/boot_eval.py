"""Checks for the BOOT feature readings, using evidence from this run."""
import re


def guest_result(lines, token):
    start = 'GR1 BEGIN ' + token
    end = 'GR1 END ' + token
    if lines.count(start) != 1 or lines.count(end) != 1:
        raise ValueError('missing or repeated guest session marker')
    first, last = lines.index(start), lines.index(end)
    if first >= last:
        raise ValueError('guest session markers are out of order')
    return lines[first + 1:last]


def exit_code(lines, tag):
    prefix = 'GR1 RC ' + tag + ' '
    values = [line[len(prefix):] for line in lines if line.startswith(prefix)]
    return int(values[0]) if len(values) == 1 and re.fullmatch(r'[0-9]+', values[0]) else None


def operations(lines):
    rows = []
    for line in lines:
        match = re.fullmatch(r'(.+?)  (already restored: )?(.+?) -> (.+)', line)
        if match:
            path, already, old, new = match.groups()
            rows.append((path, old, new, bool(already)))
    return rows


def command_output(lines, *tags):
    """Return each command's output in serial order, or empty sections."""
    start = 0
    sections = []
    for tag in tags:
        prefix = 'GR1 RC ' + tag + ' '
        ends = [i for i, line in enumerate(lines) if line.startswith(prefix)]
        if len(ends) != 1 or ends[0] < start:
            return [[] for _ in tags]
        end = ends[0]
        sections.append(lines[start:end])
        start = end + 1
    return sections


def snapshot_matches(ops, lines, applied=False):
    return bool(ops) and lines == [path + '  ' + (new if applied else old)
                                   for path, old, new, _ in ops]


def restore_output(lines):
    if any(line.startswith('GR1 RC restore-services ') for line in lines):
        _, undo, restored = command_output(lines, 'restore-services', 'restore', 'restored')
        return undo, restored
    return command_output(lines, 'restore', 'restored')


def conversion_checks(sessions, os_number, token, amd64=False):
    convert, usb1, usb2, restore = (sessions.get(tag, []) for tag in
                                    ('convert', 'usb1', 'usb2', 'restore'))
    listed, before, applied_plan, applied = command_output(
        convert, 'list', 'before', 'convert', 'applied')
    undo, _ = restore_output(restore)
    completed = sessions.get('resume', restore)
    completed_undo, restored = restore_output(completed)
    after, = command_output(sessions.get('after', []), 'after')
    plan = operations(listed)
    reversed_plan = operations(undo)
    expected_undo = [(path, new, old) for path, old, new, _ in reversed(plan)]
    remaining = [(path, new, old) for path, new, old, _ in operations(completed_undo)]
    resumed = (completed is restore or (
        exit_code(restore, 'restore') == 6 and len(remaining) <= len(expected_undo)
        and remaining == expected_undo[len(expected_undo) - len(remaining):]))
    route = ('OS %s, width amd64, route BOOT/SETUP-NT/X64' if amd64 else
             'OS %s, width x86, route BOOT/SETUP-NT/X86') % os_number
    return {
        'conversion committed': exit_code(convert, 'convert') == 3
        and 'Conversion applied. Restart required.' in applied_plan
        and route in applied_plan
        and any(line.upper().startswith('CONTROLLER PCI\\') for line in applied_plan),
        'listed conversion matches the applied plan': exit_code(convert, 'list') == 0
        and route in listed and bool(plan) and operations(applied_plan) == plan,
        'installed state matches listed old state': exit_code(convert, 'before') == 0
        and snapshot_matches(plan, before),
        'installed state matches listed new state': exit_code(convert, 'applied') == 0
        and snapshot_matches(plan, applied, applied=True),
        'post-restore plan reads the original states': exit_code(sessions.get('after', []), 'after') == 0
        and bool(plan) and operations(after) == plan,
        'restored state matches listed old state': exit_code(completed, 'restored') == 0
        and snapshot_matches(plan, restored),
        'USB desktop and disk write': 'GR1 WRITE ' + token in usb1,
        'second USB desktop and persisted write': 'GR1 READ ' + token in usb2,
        'IDE restore completed': exit_code(completed, 'restore') == 0
        and 'Restore complete.' in completed_undo and route in completed_undo,
        'undo covers the same operations and original values': bool(plan)
        and [(path, new, old) for path, new, old, _ in reversed_plan]
        == expected_undo and resumed,
    }


def media_checks(lines, medium, files, before=None, after=None, expected=None):
    checks = {
        'list succeeded': exit_code(lines, 'list') == 0,
        'write succeeded': exit_code(lines, 'write') == 0,
    }
    if medium == 'floppy':
        checks.update({
            'floppy geometry reported': any(' is a 1.44 MB floppy ' in line for line in lines),
            'installer readback': 'The floppy was written and read back successfully.' in lines,
            'entire floppy matches the packaged image': expected is not None
            and before is not None and before != expected and after == expected,
        })
    else:
        checks.update({
            'list left the folder empty': 'GR1 EMPTY' in lines,
            'installer readback': 'Setup files copied and read back successfully.' in lines,
            'only the expected root entries': sorted(
                line[len('GR1 FILE '):].upper() for line in lines if line.startswith('GR1 FILE ')
            ) == sorted(files),
            'output bytes match the package': bool(files)
            and all(exit_code(lines, 'fc-' + name) == 0 for name in files),
            'nonempty destination refused': exit_code(lines, 'repeat') == 5
            and 'Choose an existing, empty folder on a removable stick with enough space.' in lines,
        })
    return checks


def storage_attachment(tree, model, controller, storage, drive):
    """Require an attached storage child on the named live USB bus and its drive."""
    ancestors = []
    storage_node = 'dev: usb-storage, id "%s"' % storage
    route = ['dev: %s, id "%s"' % (model, controller), 'bus: %s.0' % controller, storage_node]
    attached = False
    for line in tree.splitlines():
        item = line.lstrip()
        depth = len(line) - len(item)
        if item.startswith(('bus: ', 'dev: ')):
            while ancestors and ancestors[-1][0] >= depth:
                ancestors.pop()
            ancestors.append((depth, item))
            if item == storage_node:
                attached = False
        elif (ancestors and ancestors[-1][1] == storage_node
              and item.startswith('addr ') and item.endswith(', attached')):
            attached = True
        elif attached and item == 'drive = "%s"' % drive:
            parents = [name for _, name in ancestors]
            for index in range(len(parents) - 2):
                if parents[index:index + 3] == route:
                    return True
    return False


def xhci_attachment(tree, controller, storage, drive):
    return storage_attachment(tree, 'qemu-xhci', controller, storage, drive)


def setup_checks(result, wanted):
    kinds = {step['what'] for step in result['steps']}
    disks = [step.get('disks', []) for step in result['steps'] if step['what'] == 'partitions']
    usb = result.get('usb_disks', [])
    return {
        'correct OEM option listed and selected': any(
            step['what'] == 'choice' and step.get('wanted') == wanted
            and any(wanted in row for row in step.get('listed', []))
            for step in result['steps']),
        'Setup named the selected driver for loading': any(
            wanted in row for row in result.get('loaded', [])),
        'live xHCI disk attachment': xhci_attachment(result.get('qemu_qtree', ''),
                                                    'xhci', 'ustick', 'usbd'),
        'Setup found the only hard disk': len(usb) == 1
        and disks == [usb] and 'atapi' not in usb[0].lower(),
        'text-mode file copy and restart': result.get('stage1') == 'PASS'
        and {'setup-copying', 'text-mode-complete'} <= kinds,
    }
