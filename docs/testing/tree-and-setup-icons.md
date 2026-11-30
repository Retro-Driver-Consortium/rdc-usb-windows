# USB Tree and Setup icon verification

[Design record 0123](../design/0123-tree-and-setup-icons.md).

## Generated icons and tray locator

The following ran in order on the Windows build host using Python 3 and
Windows PowerShell.

```text
python -B tests/guests/tray/selftest.py
python -B tests/guests/treewin/selftest.py
powershell -NoProfile -ExecutionPolicy Bypass -File tests/run-host-tests.ps1 -CheckIcons
```

- The tray self-test passed 100 checks. The Tree window self-test passed
  844 checks. Its tray screens use the decoded 16-pixel images generated
  by `scripts/make-icons.ps1`. The locator found each mark on its own and
  beside another green icon, returned the icon centre, and rejected two
  identical candidates. The overflow fixture found the mark above the
  normal tray strip. The tray-click adapter used the located centre on
  all six mocked profiles.
- The host runner generated `rdcutree.ico` and `rdcutree-f.ico` in a
  temporary directory. All twelve DIB images passed. Each icon had 16-,
  32- and 48-pixel images at both 4 and 32 bits. The checker read the
  4-bit palettes and indices, the AND mask at both depths, and the
  alpha bytes at 32 bits. All 14,336 pixel positions matched
  `scripts/icons/tree-icons.txt`.

## Build and resource readback

The earlier build at `333e2e28` ran `scripts/build-tree.ps1` for x86 and
amd64 and `scripts/build-installer.ps1 -ReleaseScope 98-up` on the Windows
build host. Both builds completed with zero warnings. The twelve
native-size previews were inspected. The staged ICOs matched the direct
transformation of the pinned source icons byte for byte. Static PE
readback found both six-image groups in each Tree executable and the
green group in Setup and both wizards. Each linked DIB matched its
generated image byte for byte.

All readings were on the host. The executable resource check used
static readback and the tray screens were synthetic.
