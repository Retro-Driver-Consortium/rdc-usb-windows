# 0219 - NVMEW9X.MPD at the start with no interrupt

**Status: Agreed** under the maintainers' blanket decision. The miniport is
assumed polling-capable (maintainers).

On Windows 98 SE and ME, an NVMe function bound to `*IOS` and
`NVMEW9X.MPD` takes the bounded memory-only start under the same rule as
Stor98 where its interrupt line cannot be routed. The start assumes any
`NVMEW9X.MPD` binding can poll: no version of the installed file is read
and none is required (maintainers). rdc-nvmewin 3.5 supports an IRQ-less
start. A miniport older than 3.5 may not poll, and on a machine where the
tunnel gives no interrupt it may fail to start with Code 10. Windows 98 SE
and ME then show no drive, with no hang. The release notes say that
Thunderbolt/USB4 NVMe on these systems needs RDC NVMe driver 3.5 or later.
The name comparison ignores ASCII case. The Stor98 record and threshold
(its installed Version value), xHCI binding, interrupt decision, and start
transaction keep their existing rules. Record 0026 section 4 gives the
earlier decision.

An earlier draft of this record read the installed file's version resource
through `IFSMgr_Ring0_FileIO`, with two added thunks (`VMM_GetSystemInitState`
and the IFSMgr file call) and a PE32 parser, and refused a miniport below
3.6.0.0. The maintainers dropped it for the assumption above. None of that
code remains in `rdcucm.sys`.

The binding check stays the one `CmNiBindFlagsKind` makes: `DevLoader`
`*IOS` and `PortDriver` `nvmew9x.mpd`, the routed-line rule, and the
re-check of the admitted driver before committing or reprocessing.

Host tests hold the NVMEW9X admission, the case-insensitive match, the
refusal of other miniports, the routed-line refusal, and the existing
Stor98 and xHCI cases. Build and check the imports of the WDM image. A 98 SE
and ME reading shows the 3.5 miniport starting with no interrupt, and an
older (3.4) miniport admitted, with Code 10 or no drive and no hang.
