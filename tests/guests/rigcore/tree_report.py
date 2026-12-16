"""Sections and end markers of the USB Tree's text report."""

import re


CONTROLLERS = re.compile(r"(?m)^USB host controllers(?: \(\d+\))?\r?$")
CONTROLLER_ENTRY = re.compile(r'(?m)^Controller \d+ of \d+: .*')
SETUP = re.compile(r"(?m)^Setup's log\r?$")
END = 'End of the report.'
OLD_END = 'end of device report'
XHCI_LOG = r'(?:RDC USB|rdcuxhci) driver log'


def controller_part(text):
    """None for a legacy report, empty if the new part has no closing heading."""
    start = CONTROLLERS.search(text)
    if start is None:
        return None
    end = SETUP.search(text, start.end())
    return text[start.end():end.start()].lstrip('\r\n') if end else ''


def controller_entries(part):
    """Yield each numbered entry that identifies a PCI instance."""
    for entry in CONTROLLER_ENTRY.split(part)[1:]:
        match = re.search(r"(?m)^  Instance ID:[ \t]+(PCI\\\S+)[ \t]*\r?$", entry)
        if match:
            yield match[1].upper(), entry


def nested_log(text, heading):
    """Read a legacy log's consecutive bar-prefixed lines."""
    lines = iter(text.splitlines())
    for line in lines:
        hit = re.fullmatch(r'([ \t]+\| )(' + heading + ')', line)
        if hit:
            prefix = hit[1]
            result = [hit[2]]
            for line in lines:
                if not line.startswith(prefix.rstrip()):
                    break
                result.append(line[len(prefix):])
            return '\n'.join(result)
    return ''


def xhci_log_text(text):
    """Scope log evidence to the controller part or the legacy xHCI log node."""
    part = controller_part(text)
    if part is not None:
        return part
    # Some legacy captures already contain an extracted log.
    return nested_log(text, XHCI_LOG) or text


def complete(text):
    """Require a single complete footer on the last nonblank line."""
    lines = text.rstrip('\r\n').splitlines()
    modern = CONTROLLERS.search(text) or any(line.startswith(END) for line in lines)
    marker = END if modern else OLD_END
    return ('\0' not in text and lines[-1:] == [marker] and
            sum(line.startswith(marker) for line in lines) == 1)
