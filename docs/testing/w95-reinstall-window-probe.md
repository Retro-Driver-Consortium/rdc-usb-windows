# Windows 95 reinstall and controller window probe

Windows host tests used the repository's staged runner with MSVC. The WSL
run used the same staged sources with 32-bit GCC and a scratch Makefile.
The scratch compatibility header translated fixture paths for Linux. The
scratch copy of the shipped INF inventory used LF for Linux text reads.

| Suite | Checks per run | Failures |
|---|---:|---:|
| test_di | 319 | 0 |
| test_dijob | 334 | 0 |
| test_w95 | 746 | 0 |
| test_ehci | 104408625 | 0 |

The EHCI suite also passed on Windows amd64 with the same count. When a
scratch copy of the three probe predicates accepted every value, the WSL
EHCI suite failed all 14 invalid-input checks.

Open Watcom linked RDCUDI.EXE against the Windows 98 SE DDK SetupX import
library. MSVC 6.0 linked x86 RDCUINST.EXE and compiled rdcu_ehci_pnp.c and
rdcu_ehci_pure.c with the Windows 2000 DDK release flags. The Windows 95
reinstall, fresh-install and other guest start paths await guest readings.
