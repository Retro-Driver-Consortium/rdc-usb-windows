# 0082 - Printing on Windows 95 and NT 3.1 to 4.0

Status: Agreed under the maintainers' standing instruction, question 1965.
Extends records 0071 and 0077 and function-drivers record 0058.

## 1. Install and ownership

The printer set is rdcuprnw.inf, rdcuprn.sys and rdcuprmn.dll, all three
or none in winwdm. The INF binds the two printer protocol ids, in record
0071's form. Its Windows 95 section uses *WDMKIT, copies the monitor to
SYSTEM and the image to SYSTEM32/DRIVERS, and writes the monitor Driver
and the no-clobber reset default. NT uses the .NT service and two class
ids through HOSTCTL; no monitor file or monitor key is installed there.

The Windows 95 route records all three hashes before changing files,
uses the existing recoverable file replacement and hash pruning (including
a recorded rename-aside DLL after an interrupted replacement), registers
the monitor only when its DLL, image and INF replacements succeeded, and runs
RUNDLL32 RDCUPRMN.DLL,InstallMonitor for warm registration. An existing
monitor entry naming another DLL, or an unowned installed monitor DLL,
is left and the install fails before changes. Uninstall removes only a
monitor entry naming this DLL with recorded installed bytes; a changed
entry or file is left. The owned key is removed before the DLL; a key deletion failure keeps the
DLL for retry. An already absent key permits owned DLL cleanup. Unreadable
keys or Driver values refuse registration and removal. Existing settings are not overwritten.
The reset setting is removed only with the owned monitor key.
Before registration the install record saves a PRN 1 intent line, after
ownership preflight and before any printer file changes. An absent Driver
value in an existing key is accepted only with this durable intent and
recorded installed DLL bytes; an unreadable or foreign Driver is refused.
This lets a stopped key creation finish without accepting a foreign key.

The record holds sixteen INF paths, enough for all nine current INFs;
older records keep the same text form. Its 64 hash slots cover three
retained INF generations, current images and one fully changed package.

## 2. Build and package

Only a class source whose selected commit includes its record 0058 may
build the older printer set; an earlier printer image must not be offered
on these systems. build-class invokes build-prn and build-prnmon, copying the x86 images,
import lists and stamped older INF to out/class/printer. The package holds
the set all-or-none and the installer table names each file. The checked
class pin stays at a merged commit; development builds use an explicit
class directory and an explicit source commit override without changing
that pin. The package must not silently use an override for release work.
The driver import list is held to every older-system column. The monitor
is checked by its user-mode import list. The ME/98SE system-driver route
and all other class sets stay as they are.

## 3. Checks and readings

Host checks cover INF parsing, both protocol ids, function-service choice,
owned names, all 27 readable/unreadable presence combinations, monitor
ownership decisions, hash retention and update cleanup. Run the host
suites, installer build, INF/import/text/list/arrival/fragment checks.
Build the class set from the explicit function-drivers directory.
Record actual outcomes separately. Transport does not establish spooler
printing. Spooler jobs, printed output, older NT runtime, Windows 95
first-release runtime and unplug/sleep/reconnect during a job remain owed
until recorded. NT uses a custom local port named \\.\USBPRN1, with
numbers assigned in start order, not stable printer identity.

## 4. Question 1965

(a) Recommended: carry the complete printer set and install the monitor
only on Windows 95 with recorded-byte ownership. (b) Stage only the
kernel image. Decided under the maintainers' standing instruction: (a).
The wording of this record's new installer messages and older-systems
printing instructions is taken as the recommended wording under the same
instruction.
