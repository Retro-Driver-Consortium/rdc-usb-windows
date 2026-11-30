# The link-state channel, for authors of NVMe drivers

`rdcucm.sys`, the Thunderbolt and USB4 connection manager, can tell an NVMe driver about the connection to a drive behind a tunnel: that the tunnel to the drive is up and which tunnel it is, and, where it can read it, that the tunnel went down and its PCI Express path was closed. A driver that reads this can complete its held requests at once instead of waiting for its own timeout, and can tell a drive that came back from a new one. It is the channel xHCI98's connection manager has with Stor98, carried here unchanged (design record 0028). No driver this project ships or points to reads it; this page is for those who would write one. The maintainers approved the wording inventoried at the revision named in roadmap question 30.

The interface is defined by one header, `src/wdm/cm/rdcu_linkstate.h`. It is licensed on its own under the BSD-3-Clause licence at its head, apart from the code of either side, so that a driver under another licence can include it. Its rules are numbered (R1 to R12, MD-1 to MD-6) and are the contract; this page is a guide to them, and where the two differ the header stands.

## Turning it on

The channel is off unless `RdcUsbCmLinkState` is `1` (a `DWORD` in the Thunderbolt or USB4 controller's driver key; `settings.md`). The INF writes `0`. The value is read at each start of a controller; the first start that reads `1` turns the channel on, and it stays on until Windows restarts. Set it, then restart Windows.

While it is off nothing of the channel exists: no callback object, no table, no registry locator, and the connection manager never waits for a driver's answer.

## Where the table is found

| Systems | How a driver finds the table |
|---|---|
| Windows 2000 to 10, 32- and 64-bit (interface 2) | Open the callback object `\Callback\Stor98LinkState` without creating it (`ExCreateCallback`, `Create` FALSE), at `PASSIVE_LEVEL`, and call `ExNotifyCallback(object, STOR98LS_QUERY, &table)`: the connection manager stores the table's address in `table`. A missing object means no connection manager with the channel on in this boot |
| Windows 98 SE and ME (interface 3) | A registry locator, `REG_BINARY` `LinkState` under `HKLM\System\CurrentControlSet\Services\stor98`, holding the table's linear address, its size and the boot's cookie, valid only while the dynamic key `HKEY_DYN_DATA\Stor98LinkState` answers the same cookie in this boot (the header's interface 3, R3 and R4) |

The names are the interface's own, as xHCI98 has them, kept so that a driver built for xHCI98's connection manager finds this one: a driver needs nothing named after itself. The table is in non-paged memory and is never freed while a driver can hold it; on 2000 to 10 the connection manager that published it stays loaded for the rest of the boot.

## The table

`STOR98LS_TABLE`, 272 bytes: signature `'S98L'` (`0x4C383953`), version `4`, a count of `8` entries and, on 98 SE and ME, the boot's cookie; then eight `STOR98LS_ENTRY` of 32 bytes. Each entry names one NVMe function behind a tunnel by its PCI bus and slot (`PCI_SLOT_NUMBER`), with `LinkGeneration`, the count of tunnels made to that slot, and `Flags`: `IN_USE`, `UP`, `DOWN_QUIESCED`. The connection manager writes every field but `AckGeneration` (and, on 98 SE and ME, `RemoveAck`), which are the driver's.

An entry is written as a sequence lock: `Sequence` is odd while it is written. Read it, read the fields, read `Sequence` again; an odd value, or a change, means read again later.

## What the connection manager states, and what a driver does

1. **Up.** Before Windows can enumerate the drive, the entry for its bus and slot reads `IN_USE | UP` with a new `LinkGeneration`. Record the generation when the driver binds to its controller (the header calls this the generation it is bound to). The same tunnel published again keeps its generation; only a new tunnel increments it.
2. **Down and closed.** `IN_USE | DOWN_QUIESCED`: the tunnel's PCI Express path is closed and the endpoint's reset has completed. For the bound generation or a newer one, complete the held requests, release what DMA memory is held, cancel the driver's own deadline and report the bus change. Then, only if `LinkGeneration` is still the bound one, write `AckGeneration = LinkGeneration`. A newer generation belongs to a newer instance and is never acknowledged by the old one.
3. **The wait for the answer.** The connection manager waits for that acknowledgement before it starts Windows' removal of the device, for at most 5 s on 2000 to 10 and 3 s on 98 SE and ME, and only while a driver has asked for the table (on 98 SE and ME, read the proof). A driver that never answers delays the removal by that much and no more.
4. **Down without `QUIESCED`, or an older generation,** is ignored: an entry whose `UP` is cleared with no `DOWN_QUIESCED` says only that the function is gone, not that the path is closed.

On 98 SE and ME interface 3 adds a removal transaction for an orderly removal (`RemoveSequence`, `RemoveAck`; R9): the driver answers whether it can let the drive go.

## Where the down statement is made

The statement in step 2 is made only where the connection manager can read for itself that the tunnel's slot emptied after the path closed, and only on the systems where that reading was first qualified. There are two such admissions, both of an emulator:

- **An emulator's hot-plug tunnel bridge** (an SHPC bridge with no PCI Express capability behind QEMU's vendor id `1B36h`), under the controller's firmware connection manager or the driver's own USB4 one: on Windows 2000, XP x64, 98 SE and ME.
- **An emulator's q35 PCI Express port**, under the driver's own USB4 connection manager, in the case xHCI98's record 34, section 3.11 qualified (the case D1 of a root port): on Windows 98 SE, ME, 2000, XP and XP x64.

On Thunderbolt and USB4 hardware, and everywhere else, the statement is not made: the entry's `UP` is cleared once the function no longer answers, with no `DOWN_QUIESCED`, and the driver relies on its own detection of a vanished controller, as it must without the channel.
On Vista and later the table is published and its entries written as on the others, with no `DOWN_QUIESCED` under either admission.

So on real hardware today the channel gives a driver the binding and the generation of each tunnel: enough to tell a drive that came back, or a new drive, from the one it was bound to, and nothing that replaces its own timeout.

## What it does not do

- It names no driver and asks none to register: the connection manager does not know which driver reads an entry, only that a table was asked for and which generations were acknowledged.
- It says nothing of power at a wake, and nothing of polling or interrupts.
- With `RdcUsbCmLinkState` at `0` (the default) a driver that opens the callback object finds none, and on 98 SE and ME finds no locator: it must run as it would with no connection manager.
