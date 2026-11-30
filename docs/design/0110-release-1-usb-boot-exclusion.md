# 0110. USB boot moves to release 2

Agreed (maintainers: "All USB boot to release 2, by exclusion").

## Roadmap tasks

Task 13.5 covers release 1 packages and their installer reading. Tasks 8.3
and 11.35 to 11.39 cover Setup driver media and the USB boot package,
converter, installer and documentation in release 2. Record 0012 covers
ordinary install-media integration under task 8.4.

## Source

Roadmap question 2036 records the maintainers' decision.
`docs/build-and-test.md` and the Release scope section of
`scripts/README.md` describe the 98-up build, installer and packaging
scope. Design record 0012, section 11.14, describes the two-archive layout.

## Scope

Release 1 uses the existing build scope, -ReleaseScope 98-up. Its
packages omit the entire BOOT tree, Setup driver media and the installed-system
conversion programs. Build and package steps skip BOOT inputs in this scope.
The root SETUP.EXE still starts ordinary driver Setup. Ordinary USB storage,
including USBSTOR, mass storage, UAS and their class driver installation,
keeps its existing path.

The same scope selects the installer build. Its wizard omits the Boot from
USB page and Components choices, including conversion on Windows 98 SE and
ME. The boot engine refuses dispatch in this scope before any package or
system access. Setup identifies USB boot as release 2 when it refuses
a boot switch or an option used only by the converter. Its diagnostic
puts the refused switch on a separate line. The ordinary /yes and /list
options remain available. In both scopes, /help and -help go through the
ordinary unknown-argument path, which prints installer usage. Setup help
identifies USB boot as release 2. The default scope, full, keeps the USB
boot source and the existing full package and installer paths.

## Verification

Verify both builds by inspecting the downloads and their inventories.
Check that the scoped package checks reject leaked BOOT trees, Setup media
and converters, and that the default package checks still validate BOOT.
Use host argument and wizard checks where available and guest readings for
installer interaction. Check /help and -help in both host scope builds and
read the resulting diagnostic and usage in the scoped guest console.

## Order of work

1. Use the existing 98-up scope to skip BOOT build and packaging steps.
   Check the staged packages and both downloads for excluded files.
2. Build the native installer with that scope. Check the wizard layout
   and boot switch refusals with host tests, then read them in a guest.
3. Update the roadmap, build instructions and user guides once the
   package and installer scope checks agree.

## Open questions

Question 2036 settles the release scope. What wording should Setup use
for the USB boot refusal and help?

- (a) Approve the draft wording that says USB boot will be available in
  release 2 and names the refused switch in the diagnostic.
- (b) Supply replacement wording for the diagnostic and help.

Proposed: (a).
