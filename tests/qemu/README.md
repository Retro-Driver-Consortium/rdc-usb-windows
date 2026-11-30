# QEMU composite storage and keyboard fixture

These are the patches for the NUSB matrix composite-storage case
(task 11.27, [design record 0098](../../docs/design/0098-composite-storage-fixture.md)).
It uses QEMU 11.1.2 from the `src/qemu` tree of
[usb4-emu](https://github.com/yeokm1/usb4-emu), QEMU commit
`7a1ff11a2c6bdc4f31e148b3c2d464b53c6550c4`. Obtain a copy of that
QEMU tree and commit from the maintainers. The public QEMU 11.1.2
source alone lacks the StoreJet harness. The usb4-emu repository's
`docs/TOOLCHAIN.md` at `043bd51623e1f1a4e2d343f44d0edd7358accced`
describes the Windows MSYS2 UCRT64 toolchain and dependencies.

## Apply and build

In a UCRT64 shell, use absolute paths. Set `RDC_REPO` to this repository,
`QEMU_SRC` to a disposable clean copy of the pinned QEMU source with LF
line endings, and `QEMU_BUILD` to a new build folder outside both source
trees. Supply the QEMU subprojects and Python build dependencies from
the toolchain setup.

The first patch adds the fixture and its optional `display` binding.
The NUSB matrix needs that property to send setup keys to PS/2 and the
test key to the fixture. The second patch reproduces the Windows
install-tree copy fallback used for the recorded build. It handles
WinError 1314 when configure cannot create a symbolic link. With Windows
Developer Mode enabled, the second patch is unneeded and can be omitted
from the loop.

Convert each CRLF patch to an LF copy in the scratch build folder, then
check and apply that copy to QEMU. The fixture files use CRLF and the
install-tree helper uses LF in the recorded build source.

```sh
mkdir -p "$QEMU_BUILD" || exit
for name in 0001-usb-storage-kbd.patch 0002-windows-install-tree-copy.patch; do
    patch="$QEMU_BUILD/$name"
    autocrlf=true
    if [ "$name" = 0002-windows-install-tree-copy.patch ]; then
        autocrlf=false
    fi
    python -B -c '
from pathlib import Path
import sys

source, dest = map(Path, sys.argv[1:])
dest.write_bytes(source.read_bytes().replace(b"\r\n", b"\n"))
' "$RDC_REPO/tests/qemu/src/patches/$name" "$patch" || exit
    (cd "$QEMU_SRC" &&
        git -c core.autocrlf="$autocrlf" apply --check --whitespace=error "$patch" &&
        git -c core.autocrlf="$autocrlf" apply --whitespace=error "$patch") || exit
done
```

Build from the patched source.

```sh
cd "$QEMU_BUILD" || exit
bash "$QEMU_SRC/configure" --target-list=x86_64-softmmu --disable-download \
    --disable-docs --disable-werror --enable-slirp --enable-whpx \
    --enable-sdl --disable-gtk --prefix="$PWD/install" || exit
ninja qemu-system-x86_64.exe qemu-img.exe
```

Keep the toolchain's UCRT64 runtime DLLs on `PATH` for the executable.

## Run

Set `WORK` to a fresh folder for disks and logs. Use the matching
`pc-bios` directory from the pinned QEMU tree.

```sh
qemu="$QEMU_BUILD/qemu-system-x86_64.exe"
bios="$QEMU_SRC/pc-bios"
python -B "$QEMU_SRC/tests/rdc/storage_kbd.py" "$qemu" "$WORK/composite" -L "$bios"
python -B "$QEMU_SRC/tests/rdc/storage_kbd.py" "$qemu" "$WORK/composite-bound" -L "$bios" --display-bound
python -B "$QEMU_SRC/tests/rdc/storejet.py" "$qemu" "$WORK/storejet-ohci" -L "$bios"
python -B "$QEMU_SRC/tests/rdc/storejet.py" "$qemu" "$WORK/storejet-xhci" -L "$bios" --xhci
```

The composite qtest exercises Full Speed descriptors and transfers. With
`--display-bound` it adds a VGA console and checks that unbound input
reaches PS/2 and display-targeted input reaches the USB keyboard. For
xHCI attachment and QMP input options, see `docs/qmodels-storage-kbd.md`
in the patched QEMU copy. The host-side readings and the remaining guest
evidence are in [the fixture's reading record](../../docs/testing/qemu-composite-storage.md).
