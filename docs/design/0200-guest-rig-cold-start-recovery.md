# 0200. Recover the shared guest rig cold starts

Status: requested implementation. Independent verification pending.

The Windows XP shakedown reached a stable Luna desktop. Its OCR
included an unrecognized clock row, and neither archived desktop
template matched. Mask only the taskbar clock area before desktop OCR.
Retain the shell pixel checks, the screen and foreground checks, and
the OCR allowlist for the rest of the desktop. The mask is only for
desktop recognition. Dialog recognition still uses the full frame.

Windows 98 SE ran the install batch and the before probe. Its scripting
host rejected WScript.Shell.CurrentDirectory before it could run
RDCUINST. Run the absolute package executable directly. The installer
locates the package from its executable path (the package_root function
in src/installer/rdcu_inst_eng.c). Record an attempt before the
synchronous call and report a launch error on COM1 from the script
on either guest. Also recognize the archived 98 SE scripting-host
diagnostic when it arrives on COM1.

The cold leg launches E0HELP after it has verified the live binding.
The install receipt still comes from the installer wrapper, and the
gate still requires the new binding and a healthy measurement. The
snapshot leg still requires a matching passing cold result.

The evidence is the rigcore-shake1 XP cold screenshot and the 98 SE
cold COM1 log, with the relrig-e0-shake3 setup and install sequence as
the control. Host fixtures use screen samples and OCR rows from XP
and the 98 SE COM1 diagnostic. Recheck the archived XP screenshot with
the same OCR used by the adapter. The earlier cold runs stopped before
RDCUINST. A new guest reading is needed to check the full transaction.
