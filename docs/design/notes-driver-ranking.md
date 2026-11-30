# Notes: how Windows chooses between xHCI98's INF and this project's INF for one controller

**The question this note served is closed.** Side by side with xHCI98 is dropped (maintainers: "Don't worry about this, users will uninstall their existing xhci98 if they have one."; "Yes, side by side is dropped"): this project is installed on a machine without xHCI98, so `roadmap.md` question 32 and design record 0001 Q18 are answered with no special handling for the date in `DriverVer`. The note is kept as a record of facts about how Windows ranks matching drivers; its options below are no longer before the maintainers. The upgrade from xHCI98 that came after (maintainers: "Also the installer for rdc windows needs to be able to upgrade from xhci98") leaves the answer as it is: it selects this project's driver on each device from this project's INF alone, so no ranking decides it (design record 0002, section 6.4).

A research note for `roadmap.md` question 32 and design record 0001 Q18 (the date in `DriverVer` beside the version), with task 11.17 ("A controller keeps its current driver"). It is not a design record and decides nothing; it sets out what Microsoft's documentation and the Windows 98 SE and Windows Me DDKs say, what xHCI98's INFs and installer do, what was not established, and the options for the maintainers.

## What it was written from

- **xHCI98**, xHCI98 3.6.0.0 snapshot, with these files read as held in the snapshot:
  - `src/xhci98.inf`, SHA-256 `ec8715b7cfe370b43936b1de659b9939e9d6b27e042dc7d0e1a351dc94472f9d`
  - `src/xhci98-amd64.inf`, SHA-256 `ca2d675154cddf1a48aa6747ac1cbbbfad013c9e96239219b64ca2f9400a43e5`
  - `xhciinst/inst_eng.c`, SHA-256 `59119b7d2349976fa70af62eab6d6e84d541f936647f59377a98ea5a2241a36a`
- **The Windows 98 SE DDK**, as unpacked in xHCI98's git-ignored `tools/win98ddk-extracted`: its `.TXT`, `.DOC` and `.HTM` files grepped directly, and its seven `.CHM` help files unpacked with 7-Zip into a scratch folder and grepped (`7z x <file>.CHM`, then a search for `DriverVer` and `rank`). The pages cited are in `all/OTHER/HELP_OTHER.CHM`, under `devdoc/live/win98ddk/`.
- **The Windows Me DDK documents** carried in xHCI98's git-ignored `tools/win2kddk-extracted/me_docs.CAB` (its `me_docs.inf` maps `infguide.chm` to member `ME_DOC13` and `MeDrvsgn.htm` to `ME_DOC3`), unpacked the same way.
- **Microsoft Learn**, each page cited by title and URL where it is used. The pages give no Windows 98 or Me material, and the Windows 2000 and XP ranking page of the old DDK (the one with the rank ranges for those systems) was not reachable; see "What was not established".

## 1. How Windows chooses among matching driver packages

### Windows Vista to 10 (and later)

The rank. "A rank is the sum of a signature score, a feature score, and an identifier score. A rank is formatted as 0xSSGGTHHH" and "The lower the rank, the better a match the driver package is for the device." (How Windows Ranks Driver Packages, https://learn.microsoft.com/en-us/windows-hardware/drivers/install/how-windows-ranks-driver-packages)

The order of selection, quoted from Overview of the Driver Package Selection Process (https://learn.microsoft.com/en-us/windows-hardware/drivers/install/overview-of-the-driver-selection-process):

1. "Windows selects the driver package match that has the lowest rank value as the best match for the device."
2. "For driver package matches that have equal rank, Windows selects the driver package that has the most recent date."
3. "For the driver packages that have equal rank and date, Windows selects the driver package that has the highest version."
4. "For driver packages that have equal rank, date, and version, Windows can select any driver package."

The same page: "Even though the date in the driver package has higher precedence in ranking than the version, it is recommended that both the version and the date is updated anytime there is a change in the driver package." A package matches only if "The TargetOSVersion decoration of the INF Models section that contains the matching entry applies to the operating system version on which the device is to be installed."

So the signature score, the feature score and the identifier score are not compared one after another: they are fields of one number, the signature score in the highest byte, so a better signature score wins whatever the identifier score; within one signature score, the feature score; then the identifier score. Only when the whole rank is equal do the date and then the version count.

The signature score (Signature Score, https://learn.microsoft.com/en-us/windows-hardware/drivers/install/signature-score--windows-vista-and-later-), best to worst:

1. A trusted signature: "Premium WHQL signatures and standard WHQL signatures", "Signatures for inbox driver packages", "Windows Sustained Engineering (Windows SE) signatures", and "A third-party signature using Authenticode technology", including "Drivers signed by using a code signing certificate created by the MakeCert Tool".
2. "driver packages that do not have a valid signature, but the driver package is installed by an INF DDInstall section that has an .nt platform extension."
3. "driver packages that do not have a valid signature, and the driver package is not installed by an INF DDInstall section that has an .nt platform extension."
4. "driver packages that are not signed or whose signing state is unknown."

Between Microsoft and Authenticode signatures: "If the AllSignersEqual Group Policy is disabled, Windows ranks driver packages that are signed with a Microsoft signature higher than driver packages that are signed with an Authenticode signature", and "Starting with Windows 7, the AllSignersEqual Group Policy is enabled by default. In Windows Vista and Windows Server 2008, the AllSignersEqual Group Policy is disabled by default." (Overview of the Driver Package Selection Process, above.)

The SetupAPI log names the signer classes it scores: "WHQL Logo Gold", "WHQL Logo Silver", "WHQL Unclassified", "WHQL", "INBOX", "Authenticode", and for an unsigned driver "Not digitally signed" (Driver Package Rank Information in the SetupAPI Log, https://learn.microsoft.com/en-us/windows-hardware/drivers/install/driver-rank-information-in-the-setupapi-log).

A test-signed package: the pages name no separate class for test signing. They put a MakeCert certificate's signature with the trusted signatures, and Signature Categories and Driver Installation (https://learn.microsoft.com/en-us/windows-hardware/drivers/install/signature-categories-and-driver-installation) puts a package whose signature does not validate with "Unsigned" ("These driver packages are either unsigned or have an invalid signature. Valid signatures must be created by using a certificate that was issued by a trusted Certificate Authority (CA)."). Which score a test-signed package gets on a given machine therefore turns on whether its certificate validates there; that was not established further (see below).

The feature score (Feature Score, https://learn.microsoft.com/en-us/windows-hardware/drivers/install/feature-score--windows-vista-and-later-): set by `FeatureScore=` in the DDInstall section, "feature score = (featurescore * 0x10000)"; without it "Windows uses a default feature score of 0x00FF0000"; "The lower the feature score, the better the rank". 0xFF is the worst value and the default, so `FeatureScore` can make a package rank better than one without it, never worse. Neither xHCI98 INF has a `FeatureScore` line.

The identifier score (Identifier Score, https://learn.microsoft.com/en-us/windows-hardware/drivers/install/identifier-score--windows-vista-and-later-):

| Match | Score range |
|---|---|
| A device hardware ID matches the hardware ID of a Models entry ("hardware ID match") | 0x0000 to 0x0FFF |
| A device hardware ID matches a compatible ID of a Models entry | 0x1000 to 0x1FFF |
| A device compatible ID matches the hardware ID of a Models entry | 0x2000 to 0x2FFF |
| A device compatible ID matches a compatible ID of a Models entry | 0x3000 to 0x3FFF |

Within a range, the low part is the position of the matching ID in the device's list ("The first identifier in a device identifier list has an identifier-list-position score of 0x0000, the second identifier has an identifier-list-position score of 0x0001, and so on").

The PCI IDs (Identifiers for PCI Devices, https://learn.microsoft.com/en-us/windows-hardware/drivers/install/identifiers-for-pci-devices): the PCI bus driver reports as hardware IDs, most specific first, `PCI\VEN_v&DEV_d&SUBSYS_sn&REV_r`, `PCI\VEN_v&DEV_d&SUBSYS_sn`, `PCI\VEN_v&DEV_d&REV_r`, `PCI\VEN_v&DEV_d`, `PCI\VEN_v&DEV_d&CC_ccsspp`, `PCI\VEN_v&DEV_d&CC_ccss`; and as compatible IDs a list that ends `PCI\CC_ccsspp&DT_d` (PCI Express only), `PCI\CC_ccsspp`, `PCI\CC_ccss&DT_d`, `PCI\CC_ccss`. So `PCI\VEN_xxxx&DEV_yyyy` is a hardware ID of the device (fourth in the list) and `PCI\CC_0C0330` is a compatible ID. The page adds: "In Windows 10, some IDs that previously appeared in the Hardware IDs list now appear in the list of Compatible IDs"; which IDs moved is not stated.

### Windows 2000 and XP

What was found:

- The version. INF DriverVer Directive (https://learn.microsoft.com/en-us/windows-hardware/drivers/install/inf-driverver-directive): "For Windows XP SP1, Windows Server 2003 and later versions of Windows, this value is also used by Setup, in combination with the driver rank and date, to select a driver for a device." So on Windows 2000 and on XP before SP1 the version is not documented as a criterion at all; there the rank and the date decide.
- The date. The same page: "When the operating system searches for drivers, it selects a driver that has a more recent DriverVer date over a driver that has an earlier date. If an INF has no DriverVer directive or contains an invalid date specification, the operating system applies the default date of 00/00/0000. For Windows 2000 only, unsigned drivers are also assigned a date of 00/00/0000."
- Unsigned drivers. Customized Printer Setup Operations (https://learn.microsoft.com/en-us/windows-hardware/drivers/print/customized-printer-setup-operations), describing Setup on "Windows 2000 and later": "When the driver is unsigned, Setup adds 0x8000 to the rank that the driver would have if it were a signed driver", and "For a driver whose rank is 0x1000 or larger, and isn't, therefore, a hardware ID match, Setup launches the Found New Hardware Wizard". This is the only Microsoft page found that gives the 0x8000 figure; it is a printer page that applies the general rule.
- Reading the rank. Accessing Device Driver Properties (https://learn.microsoft.com/en-us/windows-hardware/drivers/install/accessing-device-driver-properties): "On Windows Server 2003, Windows XP, and Windows 2000, you can retrieve the rank of a driver that is currently installed for a device by calling SetupDiGetDriverInstallParams", in the `Rank` member of `SP_DRVINSTALL_PARAMS`.

So, as far as found: the order is the rank (an ID-match value of the same shape as Vista's identifier score, plus 0x8000 when unsigned), then the date, then, from XP SP1 on, the version. The exact ID-match ranges for 2000 and XP (taken here as 0x0000-0x0FFF hardware ID, 0x1000 and up compatible) are not quoted from a 2000 or XP page; see "What was not established".

### Windows 98 SE and Me

- The Windows 98 SE DDK's help (`HELP_OTHER.CHM`) documents a rank in the device installer's structures: `DRIVER_NODE` ("Rank The Rank match of this driver. Ranks go from zero to n, where zero is the most compatible.", page `devinst_15wy.htm`) and `DRIVER_INFO` (the same words, `devinst_15wx.htm`), and the flag `DI_FLAGSEX_AUTOSELECTRANK0`, "Set if DiSelectDevice should automatically select rank zero match drivers" (`devinst_15ww.htm`).
- The date in `DRIVER_NODE` is "InfDate DOS date stamp of the INF file" (`devinst_15wy.htm`): the file's own time stamp, not a field of the INF.
- `DriverVer` does not appear in the 98 SE DDK's device-installation pages, nor in the Windows Me DDK's INF guide (`infguide.chm`), `MeInfGud.htm` or `MeInfFAQ.htm`. The only `DriverVer` hits in either DDK are DirectX and multimedia pages and a sample INF in `SRC_GENERAL_SYS_TEMPLATE.DOC`, none of which says how the value is used.
- The ordering rule given in the 98 SE DDK is written for printers (page `devinst_1c6o.htm`, "ID Values"): the device's IDs get positions 0, 1, 2 and so on, the INF entry's IDs likewise, and the two are added; "a driver with lower rank-order CID is considered by the operating system to be a better match for the device". The same help says "The order in which device IDs are listed in the INF file is important in determining which device driver named in the INF file is the best match for the device" (`devinst_1c51.htm`).
- Windows Me signing (Windows Me DDK INF guide, `drvrsign.htm`, also `MeDrvsgn.htm`): "The system always installs the driver that is the closest match for the hardware, whether or not that driver is signed; however, given drivers of equal rank, the system installs the signed driver rather than the unsigned driver." The same page lists the classes subject to signature detection on Me; the list as extracted reads "Display" and "Media" and does not name USB.

So for 98 SE and Me the documents establish a rank in which zero is the best match and, on Me, signature as a tie-break at equal rank. They do not establish whether 98 SE or Me compares the date of `DriverVer`, the INF file's time stamp, or the version when two drivers are of equal rank.

## 2. When the choice is made, and whether a running controller is switched

What the pages say:

- New devices. "When a device is attached, Windows needs to find a matching driver package to install." (How Windows Selects a Driver Package for a Device, https://learn.microsoft.com/en-us/windows-hardware/drivers/install/how-windows-selects-a-driver-for-a-device.) Driver Store (https://learn.microsoft.com/en-us/windows-hardware/drivers/install/driver-store): "driver staging and device installation are separate operations", and after staging "the operating system uses the driver package to automatically install new devices without requiring user interaction". Preinstalling Driver Packages (https://learn.microsoft.com/en-us/windows-hardware/drivers/install/preinstalling-driver-packages): after `SetupCopyOEMInf`, "When the user plugs in the device, the PnP manager recognizes the device, finds the driver package staged by SetupCopyOEMInf, and installs the driver package on the device."
- Windows 10's second phase. Windows 10 first installs the best package in the driver store, and then "Downloads any matching driver packages from Windows Update that are a better match" and "Searches for driver packages that were preloaded in the locations specified by the DevicePath registry value"; "If Windows 10 finds a better matching driver package in those locations than was initially installed, Windows replaces the driver package it installed from the driver store with the better match." The page describes this as part of the matching process for a device being installed; from Windows 10 1703 "the system does not search Windows Update until the next regularly scheduled daily scan" when a matching package is already in the store. (Same page.)
- Calls that re-rank devices that are already installed. `UpdateDriverForPlugAndPlayDevices` (https://learn.microsoft.com/en-us/windows/win32/api/newdev/nf-newdev-updatedriverforplugandplaydevicesa), Windows 2000 and later: "The default behavior is to only install the specified drivers if they are better match than the currently installed drivers"; with `INSTALLFLAG_FORCE` "the function installs new drivers for the device whether better drivers already exist on the computer"; without it, a driver that is not better fails with `ERROR_NO_MORE_ITEMS`. `DiInstallDriver` (https://learn.microsoft.com/en-us/windows/win32/api/newdev/nf-newdev-diinstalldriverw), Vista and later, "preinstalls a driver in the driver store and then installs the driver on devices present in the system that the driver supports": with `Flags` zero "only ... if the driver is a better match for a device than the driver that is currently installed", with `DIIRFLAG_FORCE_INF` regardless. `pnputil /add-driver ... /install` "install/update drivers on any matching devices", and "If the driver is not the highest ranked driver on the system, PnPUtil will not force it onto the device" (PnPUtil Command Syntax, https://learn.microsoft.com/en-us/windows-hardware/drivers/devtest/pnputil-command-syntax). `DiInstallDevice` (https://learn.microsoft.com/en-us/windows/win32/api/newdev/nf-newdev-diinstalldevice), Vista and later, installs the driver the caller names on the one device the caller names; with no driver named it installs "the driver that is the best match".

What follows from them: no page found says that Windows, by itself, replaces the driver of a device that is installed and running because a better-ranked package has been staged. The choice is made when a device is installed (first seen, or seen again after it was removed, or reinstalled), during Windows 10's second phase of that install, when Windows Update offers a driver, and whenever a program or the user asks for an update without forcing it: `UpdateDriverForPlugAndPlayDevices` without `INSTALLFLAG_FORCE`, `DiInstallDriver` with `Flags` zero, `pnputil /add-driver /install`, or the Update Driver wizard's automatic search. In each of those the ranking of section 1 is applied to a controller that is already running, and a better-ranked package replaces the current one.

So the worry in question 32 concerns: a controller seen for the first time or reinstalled while both packages are present; Windows 10's second phase; and any unforced update call, including one this project's own installer might make (for instance `DiInstallDriver` with zero flags, which reaches every present controller the INF matches). It does not, on the documents found, concern a running controller left alone.

## 3. What xHCI98 does today

From `src/xhci98.inf` and `src/xhci98-amd64.inf` at the commit above:

| | `xhci98.inf` (x86) | `xhci98-amd64.inf` |
|---|---|---|
| `Signature` | `"$CHICAGO$"` | `"$CHICAGO$"` |
| `Class`, `ClassGUID` | `USB`, `{36FC9E60-C465-11CF-8056-444553540000}` | the same |
| `Provider` | `%Provider%` | `%Provider%` |
| `DriverVer` | the source INF's DriverVer date, version 3.6.0.0 | the source INF's DriverVer date, version 3.6.0.0 |
| `CatalogFile` | none | `xhci98.cat`, with the comment "Made and test-signed by the packager alone" |
| `[Manufacturer]` | `%Mfg%=XhciModels,NTx86.6.0` | `%Mfg%=XhciModels,NTamd64,NTamd64.6.0` |
| Undecorated or NT 5.x models section | `[XhciModels]`: `PCI\CC_0C0330` and 152 specific `PCI\VEN_xxxx&DEV_yyyy` lines (the installer's name table), plus the four `USB\XHCI98_...` ids | `[XhciModels.NTamd64]`: `PCI\CC_0C0330` only, plus the four `USB\XHCI98_...` ids |
| NT 6.x models section | `[XhciModels.NTx86.6.0]`: `PCI\CC_0C0330` only, plus the four ids | `[XhciModels.NTamd64.6.0]`: `PCI\CC_0C0330` only, plus the four ids |
| DDInstall section names | `Xhci.Dev` (98 SE, Me), `Xhci.Dev.NTx86` (2000, XP), `Xhci.Dev6.NTx86` (Vista, 7) | `Xhci.Dev.NTamd64`, `Xhci.Dev6.NTamd64` |
| `FeatureScore`, `[ControlFlags]`, `ExcludeFromSelect` | none | none |

What this gives xHCI98's controller entries, by the rules of section 1:

- On 98 SE, Me, 2000 and 32-bit XP (the undecorated `[XhciModels]`, the INF's header comment: "Windows 98 SE and ME read the undecorated sections"; "Windows 2000 and 32-bit XP the .NTx86 sections"), a controller in the 152-line table is matched on its hardware ID `PCI\VEN_xxxx&DEV_yyyy`, a hardware ID match; any other xHCI controller only on `PCI\CC_0C0330`, a compatible ID match.
- On XP x64, Vista and 7 every controller is matched only on `PCI\CC_0C0330`, a compatible ID match against the entry's hardware ID (0x2000 range on Vista and later).
- The x86 package has no catalog and is unsigned on every system; its NT 6.x DDInstall section has the `.NTx86` extension, which on Vista and later gives the second-best signature score for an unsigned package. The amd64 package is test-signed; its score depends on whether its certificate validates on the machine (section 1).

How xHCI98's installer binds a controller (`xhciinst/inst_eng.c`, its header comment, "THE ROUTES"): on NT, the package's INFs are staged with `SetupCopyOEMInf`, then `UpdateDriverForPlugAndPlayDevices` is called "with INSTALLFLAG_FORCE on each device's own first hardware id", controllers first; the force applies to every xHCI98 device except the tunnel-port filter's first install on Windows 2000 (`call_flags`). Stor98's tunnel drives go by model selection: a class driver list over the staged INF alone, `SetupDiSetSelectedDriver`, and `DiInstallDevice` on Vista and later or `DIF_INSTALLDEVICE` on 2000 and XP. On 98 SE and Me, "where no documented interface installs a driver on a device", it copies the package to `%windir%\XHCI98`, names that folder in `DevicePath`, and prints the steps the user takes in the hardware wizard. So on NT xHCI98 binds a controller by a forced, per-device call: ranking does not decide its own install, and a later xHCI98 install takes a controller back whatever this project's package ranks.

## What was not established

- The Windows 2000 and XP page of the DDK that gave that generation's ranking ("How Setup Ranks Drivers" for Windows Server 2003, XP and 2000) could not be read: it is not on Microsoft Learn under a reachable URL and the archive copy could not be fetched. The 0x8000 figure for unsigned drivers is quoted only from the printer page above; the ID-match ranges for 2000 and XP and their exact formula are not quoted from a primary source here.
- What Windows 2000 does with two equally ranked unsigned drivers, which by the DriverVer page both carry the date 00/00/0000 there and are not compared by version.
- Whether Windows 98 SE or Me compares any date (the `DriverVer` date, or the INF file's DOS time stamp that `DRIVER_NODE.InfDate` holds) or any version between equally ranked drivers, and the formula of the 98 SE and Me rank for PCI devices.
- The signature score a test-signed package receives on Vista and later with test signing enabled, beyond what is quoted in section 1.
- Which PCI IDs Windows 10 moved from the hardware ID list to the compatible ID list.
- That no Windows version switches a running device's driver by itself when a better package is staged: this note found no page that says it does, and none that says in so many words that it never does.
- None of this was read on a machine; a reading would be the SetupAPI log's `Rank`, `Signer Score` and `DrvDate` lines (Vista and later, `setupapi.dev.log`; 2000 and XP, `setupapi.log`) for one controller with both packages staged, on each generation.

## The facts

1. Vista and later: lowest rank wins; at equal rank the later `DriverVer` date; at equal date the higher version. The rank is one number, signature score above feature score above identifier score.
2. XP SP1 and later: rank, then date, then version. Windows 2000 and XP before SP1: rank, then date; the version is not documented as a criterion. Windows 2000 gives every unsigned driver the date 00/00/0000. Setup adds 0x8000 to an unsigned driver's rank.
3. Me: rank first; at equal rank a signed driver is preferred. 98 SE and Me: rank zero is the best match. Whether a date or version is compared there is not established.
4. A hardware ID match outranks every compatible ID match on Vista and later, whatever the date; `PCI\VEN_xxxx&DEV_yyyy` is a hardware ID of a PCI device and `PCI\CC_0C0330` a compatible ID.
5. `FeatureScore` can only improve a package's rank over the default, never worsen it. `ExcludeFromSelect` removes models from the lists a user selects from by hand ("Removes ... devices from certain user interface displays, from which a user is expected to select a particular device for installation", INF ControlFlags Section, https://learn.microsoft.com/en-us/windows-hardware/drivers/install/inf-controlflags-section; on 98 SE, "will remove the device completely from the New Device Wizard"); neither page says it takes part in automatic ranking.
6. The documented times a ranking is applied are a device's install (first, or after removal), Windows 10's second phase of it, Windows Update, and unforced update calls; a forced call (`INSTALLFLAG_FORCE`, `DIIRFLAG_FORCE_INF`) or a call naming the driver (`DiInstallDevice` with a driver, `DIF_INSTALLDEVICE` after `SetupDiSetSelectedDriver`) does not rank.
7. xHCI98 3.6.0.0's INFs carry version 3.6.0.0 and the same DriverVer date; x86 unsigned, amd64 test-signed; Vista and later and XP x64 match only `PCI\CC_0C0330`; 98 SE, Me, 2000 and 32-bit XP also match 152 controllers by `PCI\VEN&DEV`. Its NT installer forces its driver onto each controller.

## What this means for "a controller keeps its current driver"

- **A running controller left alone**: on no generation do the documents found have Windows switch it because a better package was staged; the rule holds there whatever the date, unless an unforced update call, the user's automatic Update Driver search or Windows Update is made for it.
- **Vista, 7 (and XP x64)**: both drivers match on `PCI\CC_0C0330`, so the identifier scores can be equal; the signature score then decides first (a validly signed package beats an unsigned one, an unsigned one with an `.NT` DDInstall section beats one without), then the date, and only then 0.1.0.0 against 3.6.0.0. With equal signature scores, a build date later than the `DriverVer` date of xHCI98 3.6.0.0's INFs makes this project's package rank first at a controller's install and at any unforced update call, as question 32 says.
- **Windows 8 to 10**: the same rules. Any inbox package that matches a controller there carries the best signature score and so outranks an unsigned or not validly signed package at a controller's install whatever the dates; which inbox INF matches xHCI controllers, and on which ID, was not read for this note.
- **XP SP1 and later 32-bit, and 2000**: for the 152 controllers xHCI98 lists by `PCI\VEN&DEV`, xHCI98 has a hardware ID match; if this project's INF matches those only on `PCI\CC_0C0330`, xHCI98 ranks first there whatever the dates. Where both match on the same kind of ID with the same signing, the date decides on XP; on XP before SP1 and on 2000 the version does not count at all, and on 2000 two unsigned packages carry the same date 00/00/0000, so the outcome there is not established.
- **98 SE and Me**: the rank (ID positions) decides as far as documented; whether a date or the version breaks a tie is not established, so 0.1.0.0 cannot be relied on there either way. xHCI98's install route there is the user's own action in the hardware wizard.

## Options for the maintainers

Not a decision; each can be combined with the others.

- **(a) The installer alone holds the rule** (question 32 (a)). This project's installer binds a controller only by a call that does not rank: `UpdateDriverForPlugAndPlayDevices` with `INSTALLFLAG_FORCE` on the chosen device's first hardware ID (the call acts on every present device that reports that ID, so two identical controllers are reached together), or `DiInstallDevice` (Vista and later) or `DIF_INSTALLDEVICE` (2000, XP) with the driver selected, as xHCI98 does; it never calls `DiInstallDriver` with zero flags or `pnputil /install`, which reach every matching controller. What this leaves to ranking: a controller first seen or reinstalled while both packages are staged, Windows 10's second phase, the Update Driver wizard's automatic search, and Windows Update.
- **(b) A fixed date** (question 32 (b)). The build stamps a constant `DriverVer` date no later than that of xHCI98 3.6.0.0's INFs, so that at equal rank xHCI98 3.6.0.0 and any later xHCI98 release with a date no earlier wins on date, and 0.1.0.0 is never reached. It does nothing where the signature scores differ, nothing where the identifier scores differ, and is not established to matter on 98 SE and Me. The INF DriverVer page says of the date: "This date must be the most recent date of any file in the driver package." Raising this project's date later, for the parity release, would reverse it.
- **(c) A less specific match by design.** This project's INF matches controllers only on `PCI\CC_0C0330` (never `PCI\VEN&DEV`), so that on 98 SE, Me, 2000 and 32-bit XP xHCI98 keeps the 152 controllers it lists by hardware ID whatever the dates. On Vista and later both are compatible ID matches and this changes nothing.
- **(d) Matching no ID Windows reports.** The controller entries of this project's INF name an ID no controller reports, and the installer binds a controller by model selection (a class driver list over the one INF, the model selected, then `DiInstallDevice` or `DIF_INSTALLDEVICE`), the route xHCI98 uses for Stor98's drives. Windows then never chooses this driver by ranking on any NT generation, so the date and version never matter; the cost is that a new controller is never installed with it by Plug and Play, and on 98 SE and Me the user would choose it by hand in the wizard.
- **(e) Signing kept in view.** The signature score outranks the date. If this project's package is validly signed where xHCI98's is not (the x86 package has no catalog), it ranks first on Vista and later and XP whatever the date and version; if it is unsigned, its NT 6.x DDInstall section's `.NT` extension keeps it at the same score as xHCI98's. This is a fact to carry into whichever option is taken, not an option alone.
- **(f) A reading before deciding.** The SetupAPI log on one controller with both packages staged, on each generation, settles the points this note leaves not established.

`FeatureScore` and `ExcludeFromSelect` are not options for this purpose: the first can only make this project's package rank better, and the second is documented for the hand-selection lists only.
