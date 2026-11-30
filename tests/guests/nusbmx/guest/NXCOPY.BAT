@echo off
rem source destination scratch: a long copy for the QMP unplug.
copy %1 %2\BIG1.BIN >%3\BIG.TXT
copy %1 %2\BIG2.BIN >>%3\BIG.TXT
copy %1 %2\BIG3.BIN >>%3\BIG.TXT
copy %1 %2\BIG4.BIN >>%3\BIG.TXT
echo ended>%3\BIG.ON
