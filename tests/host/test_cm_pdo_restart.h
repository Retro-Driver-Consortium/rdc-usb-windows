/* Regression cases for network PDO restart and VMM host detection. */
static void fe_reenable(void)
{
    XHCI_CM_NET_INTERFACE table[2];
    NTSTATUS status;
    ULONG route;
    unsigned int i;

    reset_pdo(Win98Fe);
    Parent.Stage = CM_STAGE_ACTIVE;
    Parent.Values.Value[CM_VAL_NET] = 1;
    Parent.U4On = 1;
    start_child();
    remove_child();
    CHECK(Child.RemoveReceived && Child.Reported && Parent.Net.Report &&
          Parent.Net.Pdo == &ChildDevice && !Deletes, "REMOVE keeps the reported child");

    for (i = 0; i < 2; i++) {
        SkipQueryInterface = (BOOLEAN)(i != 0);
        status = NetCmIfAcquire(&ChildDevice, &table[i], &route);
        CHECK(status == STATUS_SUCCESS && route == i + 1 && table[i].Header.Context == &Child,
              "Initialize takes the table before START through QI or the IOCTL fallback");
        if (status == STATUS_SUCCESS) {
            CHECK(open_pnp_interface(&table[i]) == XHCI_CM_NET_E_STATE,
                  "Open still waits for START after REMOVE");
        }
    }
    CHECK(Child.Refs == 2 && AcquireQueries == 2 && AcquireIoctls == 1,
          "each acquisition owns one reference and only an unsupported QI falls back");
    start_child();
    for (i = 0; i < 2; i++) {
        if (table[i].Header.Context == &Child) {
            CHECK(open_pnp_interface(&table[i]) == XHCI_CM_NET_OK,
                  "the table acquired before START can now Open");
            table[i].Close(table[i].Header.Context);
            table[i].Header.InterfaceDereference(table[i].Header.Context);
        }
    }
    CHECK(Child.Refs == 0, "both clients release their table references");
}

static void surprise_only_acquisition(void)
{
    XHCI_CM_NET_INTERFACE table;
    ULONG route;
    unsigned int i;

    reset_pdo(Win98Fe);
    Parent.Stage = CM_STAGE_ACTIVE;
    Parent.Values.Value[CM_VAL_NET] = 1;
    Parent.U4On = 1;
    start_child();
    revoke_child(IRP_MN_SURPRISE_REMOVAL);
    CHECK(Child.SurpriseRemoved && !Child.RemoveReceived && Child.Reported &&
          Parent.Net.Report && Parent.Net.Pdo == &ChildDevice,
          "surprise-only removal leaves the current child reported");

    for (i = 0; i < 2; ++i) {
        SkipQueryInterface = (BOOLEAN)(i != 0);
        CHECK(NetCmIfAcquire(&ChildDevice, &table, &route) == STATUS_NO_SUCH_DEVICE &&
              route == 0 && table.Header.Context == NULL && Child.Refs == 0,
              "surprise-only removal rejects a fresh table and takes no reference");
    }
    CHECK(AcquireQueries == 2 && AcquireIoctls == 1, "both CM acquisition routes ran");
}

static void start_parent_at_unlink(void)
{
    OnUnlink = NULL;
    CHECK(Parent.Net.PdoMaking && Parent.Net.Pdo == NULL, "REMOVE reserves the empty slot");
    start_network_parent(1);
    CHECK(Parent.Net.Report && !CreateCalls && !Invalidates,
          "START records the report request while alias unlink is in progress");
}

static void start_during_child_unlink(void)
{
    reset_pdo(WinwdmNt4);
    Parent.Net.Report = Child.Reported = 0;
    Parent.U4On = 1;
    OnUnlink = start_parent_at_unlink;
    remove_child();
    CHECK(Parent.Net.Report && !Parent.Net.PdoMaking && !Parent.Net.Pdo &&
          Deletes == 1 && Invalidates == 1, "unlink releases the slot and asks for a new answer");
    LinkTarget = L"\\Device\\RdcuCmNet2";
    expect_network_relation(TRUE);
    CHECK(CreateCalls == 1 && Child.Reported && LinkPresent,
          "the next BusRelations creates and reports the replacement");
}

#if !defined(_WIN64)
#include "../src/wdm/net/ndis5/rdcu_n5_fe.h"

static ULONG VmmVersion, VmmVersionReads, VmmHostLookups;
static BOOLEAN VmmHostPresent;

static ULONG CmVmmVersion(void)
{
    VmmVersionReads++;
    return VmmVersion;
}

static VOID cmNvThunk(UCHAR *thunk, ULONG service)
{
    CHECK(thunk != NULL && service == 0x0146UL, "build the WDMKIT DDB thunk");
}

static PVOID FakeGetDdb(UCHAR *thunk, const char *name)
{
    CHECK(thunk != NULL && !strcmp(name, "WDMKIT  "), "query the WDMKIT DDB");
    VmmHostLookups++;
    return VmmHostPresent ? (PVOID)&VmmHostPresent : NULL;
}

#include "test_cm_vmm_host.inc"

static VOID RdcuRead9xVersion(RDCU_N5_VERSION *version, ULONG vmmVersion)
{
    if (vmmVersion >= 0x0400UL) {
        CHECK(RdcuN5ParseVersion("4.10.1998", version), "parse an FE registry version");
    }
}

#include "test_cm_9x_platform.inc"

static void vmm_host_detection(void)
{
    static const struct {
        enum platform Platform;
        ULONG Version;
        BOOLEAN HostPresent, FailAlloc, Hosted, Fe;
        ULONG Lookups;
    } cases[] = {
        {Win95, 0, TRUE, FALSE, FALSE, FALSE, 0},
        {Win95, 0x039FUL, TRUE, FALSE, FALSE, FALSE, 0},
        {Win95, 0x0400UL, FALSE, FALSE, FALSE, FALSE, 1},
        {Win95, 0x0400UL, TRUE, FALSE, TRUE, FALSE, 1},
        {Win95, 0x0400UL, TRUE, TRUE, FALSE, FALSE, 0},
        {Win98Fe, 0x040AUL, TRUE, FALSE, FALSE, TRUE, 0},
        {Win98Me, 0x045AUL, TRUE, FALSE, FALSE, FALSE, 0},
        {NativeNt, 0x0400UL, TRUE, FALSE, FALSE, FALSE, 0}
    };
    unsigned int i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        Platform = cases[i].Platform;
        VmmVersion = cases[i].Version;
        VmmHostPresent = cases[i].HostPresent;
        FailAllocation = cases[i].FailAlloc;
        VmmHostLookups = VmmVersionReads = 0;
        CmVmmHosted = CmWin98Fe = FALSE;
        cmRead9xPlatform();
        FailAllocation = FALSE;
        CHECK(CmVmmHosted == cases[i].Hosted && CmWin98Fe == cases[i].Fe,
              "hosted naming requires VMM 4.00 and WDMKIT while FE uses 4.10");
        CHECK(VmmVersionReads == (ULONG)RdcuPlatIsVmm() && VmmHostLookups == cases[i].Lookups,
              "the WDMKIT lookup requires VMM 4.00 and a thunk");
    }
}
#endif
