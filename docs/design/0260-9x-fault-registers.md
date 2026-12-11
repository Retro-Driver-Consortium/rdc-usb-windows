# 0260. Capture QEMU CPU state on a Windows 9x exception

Status: agreed for the directed guest rig correction (the 98 SE exception diagnosis).

Extend the exception handling in record 0258. After keeping the frame
and logging the fault, run HMP `info registers` and parse the hex values
of EAX, EBX, ECX, EDX, ESI, EDI, EBP, ESP, EIP and CR3 from its text.
In the 98 SE fault run, QEMU returned `unknown register` for the
register expressions used in the memory reads. Use the parsed numeric
addresses for `x/256xw` at ESP, `x/32xw` at EDI, ESI and EBX, and
`x/16xb` at EIP, in that order. Record a skip note for any memory read
whose register could not be parsed.

Last, request a best-effort dump of the guest's 256 MB of physical RAM
with `pmemsave 0 268435456 "<absolute host temporary directory>/<prefix>fault-ram.bin"`.
Use forward slashes in the quoted path. Keep the monitor responses,
including the RAM dump response, in the prefixed fault-regs.txt file
beside the frame, with each command above its response. Log the file
name after it is saved.

The raw RAM file lives in a private host temporary directory outside the
collected results. No post-run analysis in the rig reads it. After the
register transcript is closed, hash and remove any RAM file left by QEMU,
including a partial dump, before attempting Enter. Log its byte count,
SHA-256 and deletion on one line. Attempt deletion even if size or hash
collection fails and record any failure in the receipt. Keep the fault
frame and transcript.
Ignore fault-ram.bin files in Git, including older copies in shots folders.

Record a monitor exception in its command's section and continue with the
next available command. If capture or saving the file fails, still try
Enter. The existing single Enter attempt and guest fault propagation
apply in every case.

Replay a retained fatal frame with mocked monitor responses before running
the 9x fault and watcher suites. Check the parsed registers, the numeric
memory commands, the quoted RAM dump command, the file contents before
Enter and the guest fault after Enter. Exercise missing and malformed
register fields, non-text monitor responses, monitor errors during capture,
and failure to open the output file.

Mock a complete dump and a partial dump on monitor error. Verify the
cleanup and receipt before Enter, with the transcript still in shots.
Repeat with size and hash read failures.
