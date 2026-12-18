# rdcuehci.sys translated memory window on VMM

Design record [0052](../design/0052-uhci-ohci-wdm-older-systems.md),
section 5.3. The host fixture supplies a raw memory window below 4 GB
and a translated address of `00000002:12345000`. It runs the driver's
start and decodes the start-failure record.

## Before the fix

With the new `test_trlgx` case and the driver files at `1c076d9c4`,
`tests/run-host-tests.ps1 -CoreDir <core> -Msvc6 <kit> -CacheDir <before> -Suite test_trlgx -Rebuild`
reported 642 checks and 5 failures. The start returned `C00000B5`
(core gate timeout) instead of `C0000182` (device configuration error).
The record held step 14 and detail 5 instead of step 4 and detail 2.
The recorded BAR high part was 0 instead of 2.

## After the fix

`tests/run-host-tests.ps1 -CoreDir <core> -Msvc6 <kit> -CacheDir <after> -Suite test_ehci,test_ehcistage,test_ehciiso,test_ehcipci,test_trlgx -Rebuild`
passed all selected suites. `test_trlgx` reported 642 checks with no
failures. It checks that VMM refuses the window before entering the core
and records the translated address and length. The same window reaches
the core gate on NT and retains its translated high part. The pure
window selection checks in `test_ehci` passed on x86 and amd64.

The reading used synthetic resource lists and kernel calls on the host.
There was no Windows guest run.
