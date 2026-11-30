# 0099 - Build the release package inputs together

**Status: Agreed under the maintainers' decision in roadmap question 2029.** The requested independent review checked and agreed the release build inputs, including the Windows-side Watcom kit order and the stops for missing inputs.
Roadmap tasks: 8.1 and 13.6.
Source: scripts/build-vxd.ps1, scripts/build-pfw.ps1, scripts/build.ps1 and
scripts/make-packages.ps1. The core build and guide are taken from the
rdc-usb-core commit named in src/wdm/core.commit.

The release build uses scripts/build.ps1 for the Windows and class drivers,
RDCUPFW.VXD, RDCUQUAL.EXE and package assembly. The VxD comes from the existing
src/vxd build. RDCUQUAL comes from the build script in the core selected by
src/wdm/core.commit and is built before package assembly when that core
holds the field guide, as required by task 13.6. A missing builder for a core
with the guide is a build-step failure.

Use the Windows build's Watcom selection for RDCUQUAL when configured through
RDCU_WATCOM, WATCOM or tools/watcom, in that order. If none is configured,
the core's build retains its kit detection. The VxD keeps its Windows 98 SE
DDK detection. Package contents, pin selection and the field guide
requirement follow the existing release rules.

The build self-tests check both steps, the core selected for RDCUQUAL, kit
selection and failure propagation before package assembly. The requirement
to build RDCUQUAL is read from the pinned commit. If it holds the guide and
the checkout lacks the guide, the build stops before running RDCUQUAL.

The [host package reading](../testing/release-package-build-inputs.md)
records the built files and their inclusion in both base downloads.
