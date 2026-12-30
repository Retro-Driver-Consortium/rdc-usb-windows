# 0292 - Windows 98, 98 SE and ME: SYSTEM.INI's mouse line put right

**State.** Agreed, its texts approved. Changes Setup's install run on Windows 98, 98 SE and ME (`src/installer`). Related: rdc-winhid's design record 0033, "The mouse line of a HID pointer alone"; [design record 0061](0061-controller-coexistence.md), section 5.

## 1. Why

WINUSB drives the PS/2 mouse itself, and its removal can leave `[386Enh] mouse=*vmd` in `SYSTEM.INI` where Windows' own line is `mouse=*vmouse, msmouse.vxd` (WINUSB 1.4's manual says that Windows writes `*vmd`, and that its removal once left it). With `*vmd`, 98 SE loads an old VMD with three services, and Windows' own `MOUHID.VXD` calls its service 6: Windows stops with a blue screen once a USB mouse is used. ME loads no VMD, and a USB mouse does not move. rdc-winhid read both in guests, and the blue screen on the first edition too.

## 2. When the line is changed

Every install run on 98, 98 SE and ME that has a driver in it looks: the window's, the console's and the unattended one are the same run. A run of the tools alone does not, nor does Windows 95, where Windows has no HID mouse driver, nor any NT.

The value alone is changed, to `*vmouse, msmouse.vxd`, and only where all of this holds (`inst_vmd_line`):

- The value is exactly `*vmd`, whatever its case, with or without quotes, blanks around it not counted.
- `[boot] mouse.drv` is named `mouse.drv` or `rdcmou.drv` (rdc-winhid's), and so is any second line of it. These two register with VMOUSE. With any other driver Windows writes `*vmd` back and restarts, and a restart without end is worse than the fault.
- No `device=` line of `[386Enh]` names `winusb.vxd`. That line is what loads WINUSB at the start, and its removal takes the line out. Its mouse driver, `winmouse.drv`, is held by the rule before.
- `[386Enh]` has one `mouse=` line, and no `device=` line that names VMOUSE. Where a second line loads VMOUSE, the restart above comes at every start.

A PS/2 mouse whose registry key still names `WINUSB.VXD` does not hold the change back: a removal that was not finished leaves just that, together with `*vmd`.

The names are what is looked at. Another maker's driver under the name `mouse.drv` is not told from Windows' own.

## 3. Where in the run

Before the first driver is installed. A USB mouse can start during the run, on a controller that has just got its driver, and Windows then stops while `*vmd` is loaded. The start after that has the right line. The run then asks for the restart, also when it fails or is cancelled later; the line stays right in either case, and the rollback of an upgrade from xHCI98 does not touch it.

## 4. How the file is written

Windows does not start without a whole `SYSTEM.INI`, and 98 and ME have no rename that replaces a file. In this order, each step on the disk before the next (`vmd_write`):

1. `SYSTEM.INI` opened for this run alone and compared with what was read;
2. the whole new text in `SYSTEM.IN$`, beside it;
3. the line `SYSTEM.INI=SYSTEM.IN$` in the `[rename]` section of `WININIT.INI`, which Windows carries out before it reads `SYSTEM.INI` (Setup's own queue for files in use, `sys_9x_queue`, under its lock);
4. the new text over `SYSTEM.INI`, read back, and the file closed;
5. the line taken out of `WININIT.INI`;
6. `SYSTEM.IN$` deleted.

A stop before step 3 ends leaves the old file, and one after it ends in the new text. Step 5 is flushed to the disk before step 6: after a power cut a deleted file's name can be there again over clusters that are not its own, and a line that is still there would put those over `SYSTEM.INI`. `sys_9x_take_back` flushes for that now, for every file it serves.

Other lines of `WININIT.INI`, this run's and other programs', stay as they are. If one of another program names `SYSTEM.INI`, nothing is changed. The file keeps its attributes. If another program has it open, or a step before the fourth fails, nothing is changed, and Setup says what to do by hand. A file that could not be read even for the plan is only logged: whether it has the line is not known.

If the fourth step fails, the old text is written back. Where even that fails, or the line of step 5 cannot be taken out, the queue stays: the next start puts the new text in, Setup says so and the run ends there, before a driver. An install or uninstall started before that restart finds the queue, leaves it and ends the same way before its first change. A damaged file is left without its read-only attribute, so that the start can replace it.

**A change another program makes in between.** The queue holds the text as Setup read it. No program can write the file from step 1 to the end of step 4, and a change made between the reading and step 1 stops the write. After a power cut no program runs before the queue is carried out. What can be lost is a change made after a run that ended with its queue still there and before the restart it asks for: the queue then puts the whole text of before over it. After a queued replacement the file has no read-only, hidden or system attribute.

## 5. Uninstall, and a second run

Uninstall leaves the line: it is Windows' own, and `*vmd` would bring the fault back. A second run finds no `*vmd` and writes nothing.

## 6. Beside rdc-winhid

Read in its Setup's code, from the version that puts this line right itself:

- **Its Setup first.** The line is right, with its `rdcmou.drv` or Windows' `mouse.drv`; this Setup finds nothing to do. Its removal on 98 and ME writes Windows' own line where it had saved `*vmd` and `mouse.drv` goes back to Windows' own.
- **This Setup first.** It saves the right line and puts that back at its removal.
- **An earlier version of its Setup, first.** It can have saved `*vmd` and puts it back at its removal. This Setup, run again, puts it right.

Neither removal of this package touches what the other saved.

## 7. Tests

`test_vmdline`: which text is changed, the writer in a real folder with a cut at every step, a file read-only, hidden or in use, and `WININIT.INI`'s other lines byte for byte. `test_ehcistage`: before the drivers, and the restart asked for when the run fails or is cancelled. Each rule was taken out once, and a case failed.

Guests: [the readings](../testing/9x-mouse-line-readings.md).
