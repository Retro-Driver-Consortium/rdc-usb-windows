# USB Tree uninstall on Windows 98 SE, ME and 2000

One QEMU reading on each system before the fix (rigcap1 trkey).
The package's RDCUINST.EXE SHA-256 was
2e7396aebf98d1fe4ce57874af1ba0c92d0b84565465556bd28f586677db5090.
The package manifest records that hash. The source commit is unknown.
The four planted values migrated to the new key on first start. The
rig then planted the old key again for the uninstall. Preview exited
0 and left both keys and the legacy path in place. Its text check
found the executable entry and missed the two key entries. The
uninstall exited 1, produced no uninstall log at the requested path
and left both keys and the file.

Both guest scripts passed /notray to uninstall. The argument
parser rejected it before opening the log or reaching Tree cleanup.
The console's line wrap, also used for the log, split the preview's
key and disposition. The legacy path held a copy of the rig's E0CM
helper, which the original uninstall code classified by path alone.

The host Tree settings suite reproduced the parser refusal for the
9x and NT command lines before the fix. It checks those command
lines and the rendered preview after the fix. The registry removal
model covers independent removal of both leaf keys, preview without
mutation and a deletion error.

On the merged baseline, the host Tree suite reproduced 11 failures in the
identity, restart, directory and preview cases. A separate parser probe
reproduced the inaccurate refusal message. The updated suite exercises the
historical Tree resources and the helper with no resource, both restart
queues, a failed queue edit, and the leaf check and exit 4 on a blocked key.
The rebuilt RDCUINST.EXE SHA-256 is
40441a5fda20a89dec9d1d9dd94eb7eb9f7d212144fd194205c389ebb5fb46a2.

Task 11.6-R remains open on all three systems. See design record 0109.
Use the installed package's tools/rdcutree/RDCUTR32.EXE as the source of
the copy named RDCUTREE.EXE in the positive run. In the foreign run,
plant E0CM.EXE instead and require the legacy file to stay after both
preview and uninstall. In both runs verify both HKCU keys, their parent,
and that the preview leaves the fixture in place. For an in-use Tree,
check the restart request, then verify file removal after restarting.
