"""Guest volume probe policy for lane-supplied drive queries."""
from string import ascii_uppercase


# relgates stress/guest/sdready.c:41 and Windows upgrade/x98/probe.c:375.
# Check presence first. A mapped drive letter alone says nothing about media.
def probe_volumes(logical_drives, get_drive_type, probe, *, ready_media=(), start="C", errors=None):
    """Return successful probes keyed by letter.

    logical_drives is the guest's GetLogicalDrives bitmap. ready_media is
    independent evidence such as the rig's current media attachment state.
    get_drive_type and probe receive a root path such as C:\\.
    If supplied, errors receives each failing letter and the exception.
    Fixed disks and RAM disks are local. Remote drives are skipped.
    """
    letters = ascii_uppercase[2:]
    if len(start) != 1 or start not in letters:
        raise ValueError("start must be a letter from C through Z")
    if type(logical_drives) is not int or not 0 <= logical_drives < 1 << 26:
        raise ValueError("invalid logical drives bitmap")
    ready = set(ready_media)
    volumes = {}
    for letter in letters[letters.index(start):]:
        if not logical_drives & (1 << ascii_uppercase.index(letter)):
            continue
        root = letter + ":\\"
        try:
            kind = get_drive_type(root)
            if kind in (3, 6) or (kind in (2, 5) and letter in ready):
                value = probe(root)
                if value is not None:
                    volumes[letter] = value
        except (OSError, ValueError, RuntimeError) as exc:
            if errors is not None:
                errors[letter] = exc
    return volumes
