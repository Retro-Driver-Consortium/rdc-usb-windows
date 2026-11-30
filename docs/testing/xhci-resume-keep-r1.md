# Resume keep client state on Windows

This is the Windows half of rdc-usb-core record 0082, section 2, pair R1.
The builds used the paired draft at contract 0.35 with the old core pin
at 612c4094. The lane advances both Windows pins when it commits the
pair.

RdcuSvcDevClientState in rdcu_hcd_enum.c converts the borrowed device
handle with RdcuXhciDev. The controller thread protects the existing
record-keyed lookup. The provider holds PdoListLock for the sibling
scan and releases it before returning its three-bit observation. The
xHCI98 source slice 6488-6508 stays here under the arrival comparison.
EHCI supplies the zero observation.

## Host readings

Text check passed on 1767 files.

| Scope | Result |
|---|---|
| WDM build | All four rdcuxhci.sys images linked. Compiler or linker warning lines were 270 and 272 on x86, 0 and 12 on amd64, in release and test order. |
| EHCI build | Both x86 images linked, zero compiler or linker warning lines. |
| Imports | 13 binaries within their lists in release and 13 in test. |
| Host suites | 125 legs passed. test_hcd_clientstate passed 3259 checks on x86 and 3259 on amd64. |
| Pinned source | 153 files, 570001 tokens, 1723 permitted regions in 76 files and 143 line rules, zero differences. Self-test zero failures. |
| Arrival hashes | 300 rows across 14 manifests with 20 fragments gathered, every hash matched. |
| State and IRQL | 5681 state accesses across 34 files, zero outside the part. 1154 functions checked across 34 files, zero IRQL or lock gaps. |
| Object surface | 345 names in each release build and 440 in each test build, zero outside the lists. The amd64 check used native objects. |
| Fragments | 92 fragments across 12 shared lists gather. |

The new suite compiles the provider itself. Its model checks an absent
presentation, a slotless or changed-slot record, every refusal and
suspend input, pending requests, facts on later siblings, and balance
of the list hold at the modeled IRQL. It compiles the actual D0 polling
body and checks the gate release at both caller sites. It sees no wait
with Pending clear, a wait ended by the worker and a slow worker still
pending at the 15000 ms cap. Ten altered Windows copies failed at run
time, including dropped sibling observation, lost unlock and a delay
past the cap.

## Polled host follow-up

The 9x boot Own build took core f2076371 at contract 0.35 and the
pinned function-driver sources at ff11b329. Before the follow-up,
the link reported four unresolved services, including the new
RdcuSvcDevClientState and three from earlier records.

rdcumsbh.c now gives a zero client observation for the polled host.
The binding submits through the core without an additional host
transfer queue. The retry facts reflect the powered controller's
mapped window and running lifetime. The retry clock reads the existing
PIT/VMM count in 2^20 intervals of 100 ns, carrying the elapsed
millisecond count across its wrap.

| Scope | Result |
|---|---|
| 9x boot Own | 110 objects linked into RDCUMSBV.VXD, 588605 bytes. The link map gives exactly one definition of each of the four services in rdcumsbh.obj. LE checks passed with zero imported modules and one export. |
| Own host with old headers | rdcumsbh.c built against contract 0.25 headers using the Own build's flags. |
| Function-driver probe at ff11b329 | RDCUMSBV.VXD, 24229 bytes. The probe uses the function-driver sources alone. LE checks passed with zero imported modules and one export. |
| 9x host model | 30162 checks and 0 failures in each of four legs. All 57 altered copies were caught, including lost millisecond wrap and the wrong retry clock unit. |
| State | 5681 accesses across 34 files, zero fields outside the part. |
| Surface | Zero unlisted names in all four builds. Each release object set uses 345 names and each test set uses 440. Regeneration gives the same 415 entry and 579 state rows. |
| WDM and EHCI | Four xHCI and two x86 EHCI images linked again. Imports passed for 13 binaries per flavour. |
| Host suites | 125 legs passed. The x86 and amd64 client state legs each passed 3259 checks. |
| Arrival and hashes | 153 files, 570001 code tokens, 1723 permitted regions in 76 files and 143 line rules, zero differences. The 300 manifest hashes matched after refreshing the two comment-only files. |
| IRQL and fragments | 1154 functions across 34 files, zero gaps. All 92 fragments across 12 shared lists gathered. |

## Restore-path follow-up

The core adds host coverage of its restore path. The Windows build
used its paired core sources at 759cbccb, contract 0.35. The core
changes for this follow-up are confined to tests and documentation.

| Scope | Result |
|---|---|
| WDM build | All four rdcuxhci.sys images linked. Warning lines were 270 and 272 on x86, 0 and 12 on amd64, in release and test order. |
| Imports | 12 WDM binaries per flavour pass. The four xHCI images have 76 and 77 imports on x86 and 66 and 67 on amd64. |
| Host suites | 125 legs passed. The actual client-state provider passes 3259 checks on x86 and on amd64. |
| 9x boot Own and function-driver probe | Own links 110 objects with one provider for each of the four services. Both VxDs have zero imported modules and one export. |
| Pinned source | 153 files, 570001 tokens, 1723 permitted regions across 76 files and 143 line rules, zero differences. |
| State, IRQL and fragments | 5681 accesses across 34 files, zero outside the part. 1154 functions across 34 files with zero IRQL or lock gaps. All 92 fragments across 12 shared lists gathered. |
| Surface | 345 core names in each release build and 440 in each test build with zero unlisted names. The amd64 inventory uses native objects. Regeneration gives the same 415 entries and 579 state rows. |
| Text | 1767 files passed. |

The settings check on the draft reported the same 20 installer, allowance
and boot-converter diagnostics as its Windows base.

## Integration with the configuration queue and selective suspend

The WDM and EHCI builds use the merged core working tree at contract
0.35. The lane advances the pin files when it commits the pair. Windows
observes the PDO list for the keep verdicts and its active URBs for the
request-idle check. The core checks its own configuration queue. The
host runner includes the client-state and selective-suspend bridge
suites at both widths.

| Scope | Result |
|---|---|
| WDM and EHCI | Four xHCI and two x86 EHCI images linked. The xHCI warning-line counts were 270 and 272 on x86, and 0 and 12 on amd64, in release and test order. EHCI reported zero. |
| Imports | 13 binaries per flavour passed their allowlists and matched the post-0083 build's import sets. |
| Host suites | 137 legs passed. The client-state suite passed 3259 checks per width and the suspend bridge passed 407 per width. |
| 9x boot Own | 114 objects linked at the pinned function-driver commit. The map gives one client-state provider in rdcumsbh.obj. The image has zero imported modules. The 9x host model passed 30162 checks in each of four legs and caught all 57 altered copies. |
| Pinned source and hashes | 153 files, 558421 code tokens, 1749 permitted regions in 76 files and 143 line rules, zero differences. The 300 hashes in 14 manifests matched after refreshing rdcu_hcd.h. |
| State and surface | The inventory found 5162 state accesses across 34 files, zero outside the part. The driver takes 309 core names in each release build and 409 in each test build, all listed. |
| IRQL, fragments and text | 1088 functions across 34 files with zero IRQL or lock gaps. All 112 fragments across 15 lists gathered. ASCII and CRLF check passed on 1817 files. |

With the merged core, the settings check exits 1 and reports the same
21 diagnostics on the clean Windows dev snapshot and the integrated
tree. The DOS host advances its own pin in release 2. The final split
regression includes the guest readings.
