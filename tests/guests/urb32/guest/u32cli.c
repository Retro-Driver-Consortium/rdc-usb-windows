/*
 * u32cli.c - the console side of the urb32 test (tests/guests/urb32/README.md):
 * opens \\.\URB32T, the test-only function driver urb32t.sys on QEMU's
 * usb-storage device, runs each case twice and prints one line per run:
 *
 *   R U32 <case> run=<n> fn=<function> to=<timeout> nt=<NTSTATUS>
 *         call=<IoCallDriver's status> usbd=<USBD status> bytes=<n>
 *         us=<microseconds> cancel=<0|1> len=<header Length> size=<struct size>
 *         tooff=<offset of Timeout> pipe=<handle, low 32 bits> cfg=<0|1>
 *         data=<first bytes>
 *
 * Test scaffolding: no part of anything this repository ships.
 *
 *   U32CLI.EXE [case ...]     (no case: all of them, in the table's order;
 *                             else those named, in the order named)
 */

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "..\driver\urb32io.h"

#define DIR_IN      0x01    /* USBD_TRANSFER_DIRECTION_IN */
#define SHORT_OK    0x02    /* USBD_SHORT_TRANSFER_OK */

typedef struct _CASE {
    const char *Name;
    const char *What;
    ULONG Function;
    ULONG Timeout;
    ULONG Flags;
    ULONG PipeSel;
    LONG LengthDelta;
    ULONG BufferLength;
    UCHAR Setup[8];
} CASE;

/* GET_DESCRIPTOR(device, 18); a vendor request usb-storage does not know,
 * expected to be stalled (what the device answers is what the reading
 * records); CLEAR_FEATURE(DEVICE_REMOTE_WAKEUP), an OUT with no data
 * stage. */
#define GD18   { 0x80, 0x06, 0x00, 0x01, 0x00, 0x00, 0x12, 0x00 }
#define GD255  { 0x80, 0x06, 0x00, 0x01, 0x00, 0x00, 0xFF, 0x00 }
#define VIN    { 0xC0, 0x5A, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00 }
#define VOUT   { 0x40, 0x5A, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00 }
#define CLRWK  { 0x00, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00 }

static const CASE Cases[] = {
    { "c01", "0x32 GET_DESCRIPTOR(device) default-pipe flag, timeout 0",
      0x32, 0, DIR_IN | SHORT_OK, URB32_PIPE_DEFAULT_FLAG, 0, 18, GD18 },
    { "c02", "0x32 the same, timeout 5000",
      0x32, 5000, DIR_IN | SHORT_OK, URB32_PIPE_DEFAULT_FLAG, 0, 18, GD18 },
    { "c03", "0x32 the same, timeout 1",
      0x32, 1, DIR_IN | SHORT_OK, URB32_PIPE_DEFAULT_FLAG, 0, 18, GD18 },
    { "c04", "0x08 CONTROL_TRANSFER, the same request, for comparison",
      0x08, 0, DIR_IN | SHORT_OK, URB32_PIPE_DEFAULT_FLAG, 0, 18, GD18 },
    { "c05", "0x32 GET_DESCRIPTOR(device) wLength 255, short transfer allowed, timeout 5000",
      0x32, 5000, DIR_IN | SHORT_OK, URB32_PIPE_DEFAULT_FLAG, 0, 255, GD255 },
    { "c06", "0x32 vendor IN the device stalls, timeout 5000",
      0x32, 5000, DIR_IN | SHORT_OK, URB32_PIPE_DEFAULT_FLAG, 0, 8, VIN },
    { "c07", "0x32 vendor IN the device stalls, timeout 1",
      0x32, 1, DIR_IN | SHORT_OK, URB32_PIPE_DEFAULT_FLAG, 0, 8, VIN },
    { "c08", "0x32 vendor IN the device stalls, timeout 0",
      0x32, 0, DIR_IN | SHORT_OK, URB32_PIPE_DEFAULT_FLAG, 0, 8, VIN },
    { "c09", "0x32 OUT CLEAR_FEATURE(DEVICE_REMOTE_WAKEUP), no data, timeout 5000",
      0x32, 5000, 0, URB32_PIPE_DEFAULT_FLAG, 0, 0, CLRWK },
    { "c10", "0x32 vendor OUT with 8 data bytes the device stalls, timeout 5000",
      0x32, 5000, 0, URB32_PIPE_DEFAULT_FLAG, 0, 8, VOUT },
    { "c11", "0x32 GET_DESCRIPTOR(device), the first bulk pipe's handle, no default-pipe flag",
      0x32, 5000, DIR_IN | SHORT_OK, URB32_PIPE_FIRST, 0, 18, GD18 },
    { "c12", "0x32 GET_DESCRIPTOR(device), NULL pipe handle, no default-pipe flag",
      0x32, 5000, DIR_IN | SHORT_OK, URB32_PIPE_NULL, 0, 18, GD18 },
    { "c13", "0x32 GET_DESCRIPTOR(device), header Length 8 short",
      0x32, 5000, DIR_IN | SHORT_OK, URB32_PIPE_DEFAULT_FLAG, -8, 18, GD18 },
    { "c14", "0x32 GET_DESCRIPTOR(device), header Length 16 long",
      0x32, 5000, DIR_IN | SHORT_OK, URB32_PIPE_DEFAULT_FLAG, 16, 18, GD18 },
    { "c15", "0x32 GET_DESCRIPTOR(device) with the OUT direction flag",
      0x32, 5000, SHORT_OK, URB32_PIPE_DEFAULT_FLAG, 0, 18, GD18 },
    { "c16", "0x32 GET_DESCRIPTOR(device), timeout 0xFFFFFFFF",
      0x32, 0xFFFFFFFF, DIR_IN | SHORT_OK, URB32_PIPE_DEFAULT_FLAG, 0, 18, GD18 },
    /* After c11: where the stack sends a control transfer to the bulk
     * pipe, the transfer may stay pending, which reads the timeout. */
    { "c17", "0x32 GET_DESCRIPTOR(device), the first bulk pipe's handle, timeout 1000",
      0x32, 1000, DIR_IN | SHORT_OK, URB32_PIPE_FIRST, 0, 18, GD18 },
    { "c18", "0x32 GET_DESCRIPTOR(device), the first bulk pipe's handle, timeout 1",
      0x32, 1, DIR_IN | SHORT_OK, URB32_PIPE_FIRST, 0, 18, GD18 },
    { "c19", "0x32 GET_DESCRIPTOR(device), the first bulk pipe's handle, timeout 0",
      0x32, 0, DIR_IN | SHORT_OK, URB32_PIPE_FIRST, 0, 18, GD18 },
    { "c20", "0x32 GET_DESCRIPTOR(device) default-pipe flag, timeout 5000, after the bulk cases",
      0x32, 5000, DIR_IN | SHORT_OK, URB32_PIPE_DEFAULT_FLAG, 0, 18, GD18 },
    /* c15 with other timeouts: where the stack sends an OUT data stage to
     * an IN request, the transfer may stay pending, which reads the timeout
     * on the default pipe. */
    { "c21", "0x32 GET_DESCRIPTOR(device) with the OUT direction flag, timeout 1000",
      0x32, 1000, SHORT_OK, URB32_PIPE_DEFAULT_FLAG, 0, 18, GD18 },
    { "c22", "0x32 GET_DESCRIPTOR(device) with the OUT direction flag, timeout 0",
      0x32, 0, SHORT_OK, URB32_PIPE_DEFAULT_FLAG, 0, 18, GD18 },
};

static int RunOne(HANDLE h, const CASE *c, int run)
{
    URB32_IN in;
    URB32_OUT out;
    DWORD got = 0;
    ULONG i, n;
    char hex[3 * 32 + 1];

    ZeroMemory(&in, sizeof(in));
    in.Function = c->Function;
    in.Timeout = c->Timeout;
    in.TransferFlags = c->Flags;
    in.PipeSel = c->PipeSel;
    in.LengthDelta = c->LengthDelta;
    in.BufferLength = c->BufferLength;
    in.WaitLimitMs = 30000;
    memcpy(in.Setup, c->Setup, 8);
    for (i = 0; i < sizeof(in.OutData); i++) {
        in.OutData[i] = (UCHAR)(0xA0 + i);
    }
    ZeroMemory(&out, sizeof(out));
    if (!DeviceIoControl(h, IOCTL_URB32_RUN, &in, sizeof(in), &out, sizeof(out), &got, NULL)) {
        printf("R U32 %s run=%d ioctl-error=%lu\n", c->Name, run, GetLastError());
        return 1;
    }
    n = out.Bytes < 18 ? out.Bytes : 18;
    if (c->BufferLength == 0 || !(c->Flags & DIR_IN)) {
        n = 0;
    }
    hex[0] = 0;
    for (i = 0; i < n; i++) {
        sprintf(hex + 2 * i, "%02X", out.Data[i]);
    }
    printf("R U32 %s run=%d fn=0x%02lX to=%lu nt=0x%08lX call=0x%08lX usbd=0x%08lX bytes=%lu us=%lu "
           "cancel=%lu len=%lu size=%lu tooff=%lu pipe=0x%08lX cfg=%lu data=%s\n",
           c->Name, run, c->Function, c->Timeout, (ULONG)out.NtStatus, (ULONG)out.CallStatus,
           out.UsbdStatus, out.Bytes, out.Microseconds, out.CancelledByTest, out.HeaderLength,
           out.StructSize, out.TimeoutOffset, out.PipeHandleLow, out.Configured, n ? hex : "-");
    fflush(stdout);
    return 0;
}

int main(int argc, char **argv)
{
    HANDLE h;
    size_t k;
    int run, a, want;

    h = CreateFileA(URB32_USER_NAME, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        printf("R U32 open-error=%lu\n", GetLastError());
        return 2;
    }
    /* No argument: every case in the table's order. Otherwise the cases
     * named, in the order named (a case that loses the device goes last). */
    for (a = 1; a < (argc < 2 ? 2 : argc); a++) {
        for (k = 0; k < sizeof(Cases) / sizeof(Cases[0]); k++) {
            want = argc < 2 || _stricmp(argv[a], Cases[k].Name) == 0;
            if (!want) {
                continue;
            }
            printf("R U32CASE %s %s\n", Cases[k].Name, Cases[k].What);
            for (run = 1; run <= 2; run++) {
                RunOne(h, &Cases[k], run);
            }
        }
    }
    CloseHandle(h);
    return 0;
}
