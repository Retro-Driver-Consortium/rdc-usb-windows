/* The two PnP requests the NDIS 5 miniport answers for NDIS on Windows 98
 * First Edition (record 0267 section 4.2.4).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdlib.h>
#include <string.h>
#include "../wdm/net/ndis5/rdcunet.h"
#include "../wdm/net/ndis5/rdcu_n5_fe.h"
#include "test_harness.h"

#define INVALID ((NTSTATUS)0xC0000010L)

static ULONG lockDepth, defaults, skips, calls;
static PDEVICE_OBJECT calledOn;
static ULONG sleeps;

static VOID NdisAllocateSpinLock(NDIS_SPIN_LOCK *lock)
{
    *lock = 0;
}

static VOID NdisAcquireSpinLock(NDIS_SPIN_LOCK *lock)
{
    CHECK(!*lock, "lock acquired once");
    *lock = 1;
    ++lockDepth;
}

static VOID NdisReleaseSpinLock(NDIS_SPIN_LOCK *lock)
{
    CHECK(*lock, "release held lock");
    *lock = 0;
    --lockDepth;
}

/* Halt's wait: the request that is on its way down ends here. */
static ULONG *pendingActive;
static VOID NdisMSleep(ULONG us)
{
    CHECK_EQ(lockDepth, 0, "waits without the lock");
    CHECK_EQ(us, 1000, "one millisecond at a time");
    if (sleeps == 100) {
        CHECK(0, "the wait for requests on their way down ends");
        exit(1);
    }
    if (++sleeps == 3) {
        CHECK_EQ(*pendingActive, 1, "the request still counted");
        *pendingActive = 0;
    }
}

#define IoGetCurrentIrpStackLocation(irp) (&(irp)->Stack)
#define IoSkipCurrentIrpStackLocation(irp) ((void)(irp), ++skips)

static ULONG activeNow(void);

NTSTATUS NTAPI IoCallDriver(PDEVICE_OBJECT device, PIRP irp)
{
    CHECK_EQ(lockDepth, 0, "request passed down without a lock");
    CHECK_EQ(skips, calls + 1, "stack location skipped before each pass");
    ++calls;
    calledOn = device;
    CHECK_EQ(activeNow(), 1, "counted while it is down there");
    irp->IoStatus.Status = STATUS_SUCCESS;
    return STATUS_SUCCESS;
}

#include "../wdm/net/ndis5/rdcu_n5_fepnp.c"

static ULONG activeNow(void)
{
    ULONG i, n = 0;

    for (i = 0; i < NET_FE_MAX; i++) {
        n += netFeObjects[i].Active;
    }
    return n;
}

static NTSTATUS NTAPI systemDefault(PDEVICE_OBJECT device, PIRP irp)
{
    (void)device;
    CHECK_EQ(lockDepth, 0, "default called without a lock");
    ++defaults;
    irp->IoStatus.Status = INVALID;
    return INVALID;
}

static NTSTATUS NTAPI ndisPnp(PDEVICE_OBJECT device, PIRP irp)
{
    (void)device;
    (void)irp;
    return STATUS_NOT_SUPPORTED;
}

static DRIVER_OBJECT driver;
static DEVICE_OBJECT fdo[NET_FE_MAX + 1], pdo[NET_FE_MAX + 1];

static void begin(void)
{
    ULONG i;

    for (i = 0; i <= IRP_MJ_MAXIMUM_FUNCTION; i++) {
        driver.MajorFunction[i] = systemDefault;
    }
    for (i = 0; i <= NET_FE_MAX; i++) {
        fdo[i].DriverObject = &driver;
    }
    defaults = skips = calls = 0;
    calledOn = NULL;
    NetFePnpInit();
}

/* As NTKERN asks: the top object's handler, whatever it is now. */
static NTSTATUS ask(PDEVICE_OBJECT top, UCHAR minor)
{
    IRP irp;

    memset(&irp, 0, sizeof(irp));
    irp.Stack.MajorFunction = IRP_MJ_PNP;
    irp.Stack.MinorFunction = minor;
    return top->DriverObject->MajorFunction[IRP_MJ_PNP](top, &irp);
}

static void testQueries(void)
{
    ULONG minor, passed = 0;

    begin();
    CHECK_EQ(ask(&fdo[0], IRP_MN_QUERY_ID), INVALID, "without the handler QUERY_ID fails");
    NetFePnpHook(&fdo[0], &pdo[0]);
    CHECK(driver.MajorFunction[IRP_MJ_PNP] != systemDefault, "handler in place");
    for (minor = 0; minor < 0x20; minor++) {
        ULONG before = calls;
        NTSTATUS status = ask(&fdo[0], (UCHAR)minor);

        if (minor == IRP_MN_QUERY_ID || minor == IRP_MN_QUERY_CAPABILITIES) {
            CHECK(status == STATUS_SUCCESS && calls == before + 1 && calledOn == &pdo[0],
                  "identity and capabilities come from the PDO");
            ++passed;
        } else {
            CHECK(status == INVALID && calls == before, "every other request as before");
        }
    }
    CHECK_EQ(passed, 2, "two requests passed down");
    CHECK_EQ(ask(&fdo[1], IRP_MN_QUERY_ID), INVALID, "an unknown object keeps the default");
    NetFePnpUnhook(&fdo[0]);
    CHECK(driver.MajorFunction[IRP_MJ_PNP] == systemDefault, "default back after the last halt");
    CHECK_EQ(ask(&fdo[0], IRP_MN_QUERY_ID), INVALID, "and answering again");
}

static void testSeveral(void)
{
    ULONG i;

    begin();
    for (i = 0; i <= NET_FE_MAX; i++) {
        NetFePnpHook(&fdo[i], &pdo[i]);
    }
    for (i = 0; i < NET_FE_MAX; i++) {
        CHECK(ask(&fdo[i], IRP_MN_QUERY_ID) == STATUS_SUCCESS && calledOn == &pdo[i],
              "each adapter's own PDO");
    }
    CHECK_EQ(ask(&fdo[NET_FE_MAX], IRP_MN_QUERY_ID), INVALID, "past the table the default");
    NetFePnpUnhook(&fdo[NET_FE_MAX]);
    NetFePnpUnhook(&fdo[2]);
    CHECK_EQ(ask(&fdo[2], IRP_MN_QUERY_ID), INVALID, "a halted adapter is not passed down");
    CHECK(ask(&fdo[3], IRP_MN_QUERY_ID) == STATUS_SUCCESS && calledOn == &pdo[3],
          "the others still are");
    NetFePnpHook(&fdo[2], &pdo[NET_FE_MAX]);
    CHECK(ask(&fdo[2], IRP_MN_QUERY_CAPABILITIES) == STATUS_SUCCESS && calledOn == &pdo[NET_FE_MAX],
          "started again with a new PDO");
    for (i = 0; i < NET_FE_MAX; i++) {
        CHECK(driver.MajorFunction[IRP_MJ_PNP] != systemDefault, "handler stays until the last");
        NetFePnpUnhook(&fdo[i]);
    }
    CHECK(driver.MajorFunction[IRP_MJ_PNP] == systemDefault, "default back");
    NetFePnpHook(&fdo[0], &pdo[0]);
    CHECK_EQ(ask(&fdo[0], IRP_MN_QUERY_ID), STATUS_SUCCESS, "put in again after a stop");
    NetFePnpUnhook(&fdo[0]);
}

static void testDrain(void)
{
    begin();
    NetFePnpHook(&fdo[0], &pdo[0]);
    (void)ask(&fdo[0], IRP_MN_QUERY_ID);
    CHECK_EQ(netFeObjects[0].Active, 0, "nothing counted once a request is back");
    sleeps = 0;
    NetFePnpUnhook(&fdo[0]);
    CHECK_EQ(sleeps, 0, "no wait with nothing on its way");

    NetFePnpHook(&fdo[0], &pdo[0]);
    netFeObjects[0].Active = 1;     /* a request inside the PDO's driver */
    pendingActive = &netFeObjects[0].Active;
    NetFePnpUnhook(&fdo[0]);
    CHECK_EQ(sleeps, 3, "waits until the request is back");
    CHECK_EQ(lockDepth, 0, "lock released after the wait");

    NetFePnpHook(&fdo[0], &pdo[0]);
    NetFePnpHook(&fdo[1], &pdo[1]);
    netFeObjects[1].Active = 1;     /* another adapter's request */
    sleeps = 0;
    NetFePnpUnhook(&fdo[0]);
    CHECK_EQ(sleeps, 0, "another adapter's request is not waited for");
    netFeObjects[1].Active = 0;
    NetFePnpUnhook(&fdo[1]);
}

static NET_ADAPTER adapter;
static ULONG steps, freed;

static VOID NdisFreeSpinLock(NDIS_SPIN_LOCK *lock)
{
    (void)lock;
}

static VOID NdisFreeMemory(PVOID memory, UINT length, UINT flags)
{
    CHECK(memory == &adapter && length == sizeof(adapter) && !flags, "adapter freed");
    ++freed;
}

VOID NetRxFree(PNET_ADAPTER a)
{
    (void)a;
}

VOID NetCmRelease(PNET_ADAPTER a)
{
    (void)a;
    CHECK(driver.MajorFunction[IRP_MJ_PNP] == systemDefault,
          "handler out before the PDO's table is given back");
    ++steps;
}

#if NET_DEFER
VOID NetUpFree(PNET_ADAPTER a)
{
    (void)a;
}
#endif

#include "test_n5_fepnp.inc"

static void start(ULONG vmm, const char *text)
{
    RDCU_N5_VERSION version = { 0, 0, 0 };

    if (text != NULL) {
        CHECK(RdcuN5ParseVersion(text, &version), "version text");
    }
    memset(&adapter, 0, sizeof(adapter));
    testInitializeObjects(&adapter, &fdo[0], &pdo[0], vmm, version);
    CHECK(adapter.Lower == &pdo[0], "the PDO kept");
}

static void testAdapter(void)
{
    static const struct { ULONG Vmm; const char *Text; int Hooked; } systems[] = {
        { 0x040A, "4.10.1998", 1 }, { 0x040A, NULL, 1 },    /* FE, a build not read */
        { 0x040A, "4.10.2222", 0 }, { 0x045A, "4.90.3000", 0 }, { 0, NULL, 0 }
    };
    ULONG i;

    for (i = 0; i < sizeof(systems) / sizeof(systems[0]); i++) {
        begin();
        start(systems[i].Vmm, systems[i].Text);
        CHECK_EQ(ask(&fdo[0], IRP_MN_QUERY_ID) == STATUS_SUCCESS, systems[i].Hooked,
                 "answered on first edition before the start goes on, elsewhere left alone");
        netFreeAdapter(&adapter);
        CHECK(steps == i + 1 && freed == i + 1, "adapter torn down");
    }
    begin();
    driver.MajorFunction[IRP_MJ_PNP] = ndisPnp;
    start(0x040A, NULL);
    CHECK(driver.MajorFunction[IRP_MJ_PNP] == ndisPnp, "SE with a build not read keeps NDIS's handler");
    driver.MajorFunction[IRP_MJ_PNP] = systemDefault;
    netFreeAdapter(&adapter);
}

static void testLeftAlone(void)
{
    begin();
    driver.MajorFunction[IRP_MJ_PNP] = ndisPnp;
    NetFePnpHook(&fdo[0], &pdo[0]);
    CHECK(driver.MajorFunction[IRP_MJ_PNP] == ndisPnp, "a handler of NDIS's own stays");
    NetFePnpUnhook(&fdo[0]);
    CHECK(driver.MajorFunction[IRP_MJ_PNP] == ndisPnp, "and after the halt");

    begin();
    NetFePnpHook(NULL, &pdo[0]);
    NetFePnpHook(&fdo[0], NULL);
    NetFePnpHook(&fdo[0], &fdo[0]);
    NetFePnpUnhook(NULL);
    CHECK(driver.MajorFunction[IRP_MJ_PNP] == systemDefault, "nothing done without both objects");

    begin();
    NetFePnpHook(&fdo[0], &pdo[0]);
    driver.MajorFunction[IRP_MJ_PNP] = ndisPnp;
    NetFePnpUnhook(&fdo[0]);
    CHECK(driver.MajorFunction[IRP_MJ_PNP] == ndisPnp, "a later handler is not overwritten");
}

int main(void)
{
    RdcuHostNoDialogs();
    testQueries();
    testSeveral();
    testDrain();
    testAdapter();
    testLeftAlone();
    printf("test_n5_fepnp: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
