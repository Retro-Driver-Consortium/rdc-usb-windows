# stage_s5dev.py ROOT STAGE : the drivers' own functions that test_s5dev
# compiles: how a system S5 is answered with or without a device request
# (issue 0129). Bodies are taken as they stand; a missing one stops the run.
from pathlib import Path
import re
import sys

root, stage = map(Path, sys.argv[1:3])


def bodies(path, names):
    source = (root / path).read_text(encoding='ascii')
    out = []
    for name in names:
        found = re.search(r'(?ms)^\w[^;\n]*\b' + name + r'\([^;]*?\)\n\{.*?^\}', source)
        if found is None:
            sys.exit('test_s5dev: missing %s in %s' % (name, path))
        out.append(found[0])
    return '\n\n'.join(out) + '\n'


for target, path, names in (
        ('s5dev_xhci.inc', 'src/wdm/rdcu_hcd_power.c',
         ('hcdDirectTransitionGated', 'hcdSystemRequest', 'hcdDirectTransition', 'hcdSystemDone')),
        ('s5dev_ehci.inc', 'src/wdm/ehci/rdcu_ehci_pnp.c', ('ShutStop', 'SysWork', 'FdoPower'))):
    (stage / target).write_bytes(bodies(path, names).replace('\n', '\r\n').encode('ascii'))
