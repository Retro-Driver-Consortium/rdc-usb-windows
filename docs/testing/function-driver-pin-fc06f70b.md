# Function-driver pin fc06f70b

Roadmap task 8.8 and design record 0012, section 11.2. The Windows package
pin moves from `559f79a66624ce9ccafd31af409fe0168b951709` to
`fc06f70ba73673b2110fdbe15b520a63d1ec2520`. The
[previous pin reading](function-driver-pin-559f79a6.md) records the
comparison baseline.

The NT storage front end queues cache flush and shutdown requests in the
same FIFO as writes, including writes submitted while a flush is pending.
A flush failure caused by a removed device is logged at information
level. On late insertion, the front end uses the placeholder slot's
SCSI address to identify the native disk and refreshes its numbered
partition devices with read-only queries. It assigns letters after
matching each refreshed partition to its extent in the disk layout.
Function-driver design record 0029 describes these changes.

The pin also includes the function-driver wording approval recorded in
its roadmap question 1333. It updates comments and approval markers
while retaining the approved strings.

The Windows host-suite fixture reads rdcuas.inf from the pinned Git tree.
It resolves src/class/uas/rdcuas.inf and accepts src/basic/uas/rdcuas.inf
for earlier pins.

## Whole build and package comparison

The build ran with complete BOOT inputs on 64-bit Windows 11 Pro
(10.0.26300), using Windows `8aa9f60d` plus the pin and fixture changes.
All 784 integrated and 784 standalone check cases passed. The suites
check passed its 29 self-test cases after the UAS fixture change.
The import checks covered 160 release and 161 QEMU images. The
function-driver build checked all 57 x86 storage imports against the
WINWDM.386 source, and the Windows allowlist check passed.

The archives from `9daf2ad0` matched their recorded hashes. Release
went from 165 to 174 entries and QEMU from 162 to 171. Both archives
added nine paths and kept every previous path. Windows dev enabled
UAS staging and added the 98/ME Realtek INF. The staged
`rdcumsc.inf` and both copies of `rdcumsio.inf` changed only in approval
comments. The newly staged UAS and Realtek INFs also carry the approval
comments. SHA256.TXT and each zip entry were checked against the
staged files. Hashes changed at 82 existing release paths and 79
existing QEMU paths.

The staged x86 `rdcumsc.sys` grew from 156032 to 156576 bytes. Both
storage paths and all seven NT BOOT providers carry the exact same
storage payload in each archive. The Windows dev merge also keeps
the providers' resource section resident after initialization. The
W9X ownership probe grew from 603569 to 603577 bytes and its OWN.JSON
records the new pin. The storage IOS bridge is byte-identical.

The other previously staged function-driver binaries that changed
have COFF timestamp and PE checksum differences, plus export
timestamp differences for `hidclass.sys` and `rdcuprmn.dll`. Comparing
the UAS binaries with the previous build's unstaged UAS outputs gives
the same timestamp and checksum changes for the x86 and amd64 SYS
files. The UAS IOS bridge is byte-identical.

The existing WDMHOST.SYS matches the previous package byte for byte
and lacks the two BootDiskWaitMs markers required by the function-driver
installed USB boot rig. The package comparison and import checks are
host readings. No guest ran for this pin.

The pin was later moved to 29fca38f. See the
[follow-up pin reading](function-driver-pin-29fca38f.md).
