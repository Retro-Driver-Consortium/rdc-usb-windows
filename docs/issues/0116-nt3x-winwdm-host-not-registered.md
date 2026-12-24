# 0116 - Windows NT 3.1 to 3.51: after rdc-winwdm's Setup, this package's Setup says rdc-winwdm was not found

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Open in 0.2.1.0. Emulator readings. With rdc-winwdm 1.7 and older, run `HOSTCTL host register` from the kit's `nt3-4\host\` folder before this package's Setup. This package's next release says that the host service is not registered and names the command (design record 0097, last section). rdc-winwdm 1.8 is to register the service itself on these systems.

## What was observed

On Windows NT 3.1, after rdc-winwdm 1.7's `nt3-4\SETUP.EXE /S` and a restart, there is no `Services\WDMHOST` key. This package's Setup 0.2.1.0, run after the kit's Setup, answers "This Windows needs rdc-winwdm, installed first, and it was not found" and changes nothing.

On NT 3.1, 3.50 and 3.51, `HOSTCTL host register`, run after the kit's Setup, reported that it registered the `WDMHOST` service, so none of the three had it (one run on each).

rdc-winwdm's own guide (`docs/using/install.md`) says that the Program Manager wizard only stages its choices for `HOSTCTL install` or `HOSTCTL host register` to apply when it creates `WDMHOST`. This package's guide does not mention the step.
