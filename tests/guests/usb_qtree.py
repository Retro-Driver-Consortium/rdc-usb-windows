"""USB attachment evidence from QEMU monitor device trees."""

import re


def _usb_device_on_port(tree, driver, device, bus, port):
    """The qtree subtree of an attached USB device on the specified parent bus."""
    lines = tree.splitlines()
    node = 'dev: %s, id "%s"' % (driver, device)
    matches = [i for i, line in enumerate(lines) if line.strip() == node]
    if len(matches) != 1:
        return ''
    index = matches[0]
    depth = len(lines[index]) - len(lines[index].lstrip())
    parent = next((line.strip() for line in reversed(lines[:index])
                   if line.lstrip().startswith(('dev: ', 'bus: ')) and len(line) - len(line.lstrip()) < depth), '')
    if parent != 'bus: ' + bus:
        return ''
    end = next((i for i in range(index + 1, len(lines))
                if lines[i].strip() and len(lines[i]) - len(lines[i].lstrip()) <= depth), len(lines))
    block = '\n'.join(lines[index + 1:end])
    attached = re.search(r'(?m)^ {%d}addr \d+\.\d+, port %s, speed [^\n]+, attached$'
                         % (depth + 2, re.escape(str(port))), block)
    return block if attached else ''


def usb_scsi_disk_on_port(tree, driver, device, bus, port, drive):
    # Check the storage function and its own SCSI disk in the live topology.
    block = _usb_device_on_port(tree, driver, device, bus, port)
    scsi = re.search(r'(?m)^( +)bus: %s\.0$' % re.escape(device), block)
    if not scsi:
        return False
    indent = scsi[1]
    disk = False
    for line in block[scsi.end():].splitlines():
        if not line.strip():
            continue
        if not line.startswith(indent + ' '):
            break
        if line.startswith(indent + '  dev: '):
            disk = line == indent + '  dev: scsi-hd, id ""'
        elif disk and line == indent + '    drive = "%s"' % drive:
            return True
    return False
