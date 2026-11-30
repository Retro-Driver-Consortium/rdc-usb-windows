# 0120. Use the explicit release date for Windows downloads

**Status: Agreed.** The maintainers fixed the release 1 date regardless
of build time and approved the release-date lines in the root README
and the release notes as a one-time exception to the rule on dates in
AGENTS.md. Neither document is in the downloads.

Release packaging, candidate builds and ordinary package test signing
for a candidate require RDCU_DRIVERVER_DATE in MM/dd/yyyy. Certificate
preflight alone can run without it. The ZIP writer uses
that calendar day at midnight for every entry, including SHA256.TXT,
with the same payload bytes and entry order. The release download check
also holds the ZIP entries to that day. The USB Tree uses the ISO day
at midnight in its build stamp when the input is present. The compiler
clock remains available to developer builds without a pin.

A full-scope candidate without BOOT inputs collects each base archive as
rdcu-<flavour>-partial.zip. With BOOT inputs it requires the complete
rdcu-<flavour>.zip, also used in 98-up scope. A standalone full-scope
candidate step uses the same BOOT input argument or environment setting
as the build. Exercise collection with a stale complete ZIP beside the
partial archive.

After MakeCat and before signing, set the unsigned catalog's ThisUpdate
to midnight UTC when the input is present. Check the unsigned PKCS#7
envelope and CTL layout before replacing the field. All other catalog
bytes, certificate validity, signing time, VERSIONINFO and BOOT stay
as they were.

Check ZIP entries, Tree images and newly generated unsigned catalogs
for two different input days. Read the images without running them.
Check the download bytes and the catalog bytes outside ThisUpdate.
Check that the unpinned developer Tree embeds the compiler date and time.
The date pass-through is covered in separate tests. test-checks.ps1 uses
stand-ins to check that the candidate build passes the pin to Tree and
packaging. test-sign-test.ps1 sets the pin in the environment, signs a
stamped catalog with a throwaway test key and verifies the signature and
ThisUpdate.

At publication, update the root README's release status to say that
release 1 is published.
