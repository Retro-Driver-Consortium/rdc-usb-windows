# 0119 - Wrong and cut-off texts in the 0.2.2.0 package

**State:** open, for the next version. Read in an emulator or in the package's files.

- Without rdc-winwdm, Setup on Windows 95 and NT 3.1 to 4.0 points to a folder `NT3` or `DESKTOP` of the rdc-winwdm download that no longer exists; its `SETUP.EXE` is at the top. 0.2.1.0 has the same.
- The package's `readme.txt` says to uninstall in Add/Remove Programs. Windows 95 and NT 3.1 to 4.0 have no entry there: run `SETUP.EXE /uninstall` from the unzipped package. 0.2.1.0 has the same.
- On Windows NT 3.51 the check box on the uninstall page is cut off at the right: "...or accept that USB ones will st". [Picture](0119-nt351-uninstall-checkbox.png)
- On Windows 95, `INSTALL.BAT /console` prints a stray "File not found" line before it goes on.
