# wmake makefile for XHCIDI.EXE, the Windows 98 SE and ME device install
# helper (design record 27 section 3.2). Run build.cmd, which stages the
# DDK's headers and import library into obj\ and sets INCLUDE to obj\inc
# and Open Watcom's h, in that order.
#
# -bt=windows the Windows 3.x target   -ml  the large model: setupx.h's
# -zW Windows prologue and epilogue         structures hold far pointers
# -zu SS is not assumed to be DGROUP   -s   no stack checks
# -wx every warning, -we each an error -oas size, relaxed aliasing
#
# di_core.c is the pure part the host suite test\test_di.c also builds.

CC = wcc
CFLAGS = -bt=windows -ml -zW -zu -s -wx -we -zq -oas

OBJS = rdcudi.obj rdcu_di_sys.obj rdcu_di_core.obj

# option map: the linker's copyright lines, which NOTICE.TXT carries, and
# the runtime modules it bound (record 27 section 3.4). rdcudi.ver, the
# version resource, is made of rdcudiv.rc by build-programs.psm1.
rdcudi.exe : $(OBJS) obj\setupx.lib rdcudi.rc rdcudi.ver
	wlink system windows option quiet option map=rdcudi.map option stack=16k name $^@ file { $(OBJS) } library obj\setupx.lib
	wrc -q -bt=windows rdcudi.rc $^@

.c.obj :
	$(CC) $(CFLAGS) $[@

rdcudi.obj : rdcudi.c rdcu_di_sys.h rdcu_di_core.h ../../include/rdcu_version.h obj\inc\setupx.h obj\inc\windows.h
rdcu_di_sys.obj : rdcu_di_sys.c rdcu_di_sys.h rdcu_di_core.h obj\inc\setupx.h obj\inc\windows.h
rdcu_di_core.obj : rdcu_di_core.c rdcu_di_core.h

clean : .SYMBOLIC
	-rm -f *.obj *.err rdcudi.exe rdcudi.map
