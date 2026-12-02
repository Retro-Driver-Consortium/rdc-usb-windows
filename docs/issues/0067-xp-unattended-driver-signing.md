# 0067 - Windows XP driver signing can pause unattended Setup

**State:** Documented Windows XP limitation.

On Windows XP SP3, two emulator runs of Setup 0.1.1.0 with
`/unattended /upgrade` stopped at Windows' Software Installation Logo
prompt under the default unsigned-driver policy, Warn. The UAS disk was
present at the start of one run and connected later in the other. Both
screens show the prompt and both setup launches recorded result 999 in
their serial logs (x98upg-d1-xp-present-6 and x98upg-d1-xp-late-1).

Later XP SP3 emulator runs with the UAS disk present and with it absent
at the start each needed five **Continue Anyway** responses. Click
**Continue Anyway** for each unsigned driver Windows asks about, or set
the driver signing policy to **Ignore** before starting Setup. Setup
never changes that policy. See
[The unattended mode](../using/install-unattended.md#the-unattended-mode).
