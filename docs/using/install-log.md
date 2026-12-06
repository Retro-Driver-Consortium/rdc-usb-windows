# The install log

Every run of the installer that installs, updates, uninstalls or sets a value writes a log of what it did: the graphical installer (`RDCUWIZ.EXE`, and its unattended mode), the console installer (`INSTALL /console`, `RDCUINST.EXE`) and the script installer (`RDCUSCR.EXE`), and their 64-bit programs. The maintainers approved the wording inventoried at the revision named in roadmap question 30.

## Where it is written

- **With `/log <path>`:** in that file, and nowhere else. When that file cannot be written, the run says "Cannot write the log to <path>. Continuing without a log." and goes on without one.
- **Without `/log`:** in `RDCUINST.LOG` at the root of the drive Windows is on, `C:\RDCUINST.LOG` on most machines.
- **When that file cannot be written** (a read-only file or drive):
  - on Windows 98 SE and ME, the installer tries `RDCUINST.LOG` in the temp folder (the temp folder Windows gives, `C:\WINDOWS\TEMP` unless it was changed). Where it can write there, the run says "Cannot write the log to C:\RDCUINST.LOG. Using <that file>.", that file says the root's could not be written, and while that file is there, each run that writes the root's file again says there that another log may be at that file. Where it cannot write there either, the run says "Cannot write the log to C:\RDCUINST.LOG or <the temp folder's file>." and "Continuing without a log.", and goes on without one;
  - on Windows 2000 and later, nowhere: the run says "Cannot write the log to C:\RDCUINST.LOG. Continuing without a log." and goes on.

The console and the script installer say where it went at the start of the run (`Log: <file>`, or `Log: none`) and at its end (`Exit code N. The log is <file>.`); the graphical installer shows it on its first page as `Log file: <file>` (or `Log file: none`), a long path shortened in the middle.

`/list` (what an install would do) and `/devices` write no log unless `/log` names one; `/set /show` writes none. `/eject` writes its log as any other run.

## What it holds

The file is appended to, never replaced: each run adds its part after the earlier runs'. Every line starts with the time it was written, `[hh:mm:ss.mmm]`. A part starts with a head line naming the program, its version, the date and the time:

```
[<time>] ==== rdcuinst 0.1.4.0, <date> <time> ====
```

The program is `rdcuinst` for the console installer, `rdcuwiz` for the graphical installer, `rdcuwiz /unattended` for its unattended mode and `rdcuscr` for the script installer. Then come the command line, word by word, every line the run showed, and lines that go to the log alone: what it found on the system, each step it took and its result. The last line is `exit N`, the run's exit code.

To report a problem with an install, send this file.
