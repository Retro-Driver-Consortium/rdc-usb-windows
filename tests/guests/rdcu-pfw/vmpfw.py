r"""Windows 95, 98 SE and ME guests with a PCI-to-PCI bridge chain whose
64-bit prefetchable windows the firmware places above 4 GB (layout high) or
below it (layout low). Uses vm9x.py's start and host side.

  python vmpfw.py --port N start --dir D --tag T --os 95|98|me --layout high|low|none
  python vmpfw.py mk --dir D --base IMAGE [--medium FOLDER] [--vxd OUT]

--vxd names a build's out\vxd\x86: its RDCUPFW.VXD (the release image, which
guest\INSTR.BAT installs) and qemu\RDCUPFW.VXD as RDCUPFWQ.VXD (the test
build's, which guest\INSTQ.BAT installs) go into the medium.
other commands are vm9x.py's (shot, keys, type, run, hmp, quit)."""
import os
import shutil
import subprocess
import sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.environ.get('VM9X', os.path.join(HERE, '..', 'rdcu-9x')))
import vm9x

def bridges(layout):
    if layout == 'none':
        return []
    # Root, upstream and two downstream bridges, as a 4G-off ASM4242 is laid
    # out: 4 GB, then 2 MB in each tunnel port's window.
    root = '4G' if layout == 'high' else '8M'
    r = ['-device', 'pci-bridge,id=br,bus=pci.0,addr=8,chassis_nr=1,shpc=off,msi=off,mem-reserve=4M,pref64-reserve=' + root,
         '-device', 'pci-bridge,id=bu,bus=br,addr=1,chassis_nr=2,shpc=off,msi=off,mem-reserve=4M,pref64-reserve=4M']
    for i in (1, 2):
        r += ['-device', 'pci-bridge,id=bt%d,bus=bu,addr=%d,chassis_nr=%d,shpc=off,msi=off,mem-reserve=1M,pref64-reserve=2M' % (i, i, i + 2),
              '-device', 'e1000,id=n%d,bus=bt%d,addr=1,romfile=' % (i, i)]
    return r

argv = sys.argv[1:]
def opt(n, default):
    if n in argv:
        i = argv.index(n); v = argv[i + 1]; del argv[i:i + 2]; return v
    return default
if 'mk' in argv:
    d, base = opt('--dir', None), opt('--base', None)
    os.makedirs(d)
    base = os.path.abspath(base)
    fmt = 'qcow2' if base.endswith('qcow2') else 'raw'
    subprocess.run([vm9x.qemu_img(vm9x.shutil.which('qemu-system-x86_64')), 'create', '-q', '-f', 'qcow2', '-b', base, '-F', fmt, os.path.join(d, 'disk.qcow2')], check=True)
    vxd = opt('--vxd', None)
    shutil.copytree(os.path.join(HERE, opt('--medium', 'guest')), os.path.join(d, 'medium'))
    if vxd:
        shutil.copy(os.path.join(vxd, 'RDCUPFW.VXD'), os.path.join(d, 'medium', 'RDCUPFW.VXD'))
        shutil.copy(os.path.join(vxd, 'qemu', 'RDCUPFW.VXD'), os.path.join(d, 'medium', 'RDCUPFWQ.VXD'))
    sys.exit(0)
osn, layout = opt('--os', '98'), opt('--layout', 'none')
if osn == '95':
    vm9x.MACHINE[:] = ['-machine', 'pc,usb=off', '-cpu', 'pentium', '-m', '32', '-icount', 'shift=2']
else:
    # 98 SE and ME alike
    vm9x.MACHINE[:] = ['-machine', 'pc,usb=off', '-cpu', 'pentium3', '-m', '256']
vm9x.CONTROLLERS['xhci'] = bridges(layout)
if 'start' in argv:
    d, t = argv[argv.index('--dir') + 1], argv[argv.index('--tag') + 1]
    argv += ['--qemu-arg=-d', '--qemu-arg=trace:pci_cfg_write,trace:pci_cfg_read', '--qemu-arg=-D', '--qemu-arg=' + os.path.join(d, 'trace-%s.log' % t)]
sys.argv = [sys.argv[0]] + argv
vm9x.main()
