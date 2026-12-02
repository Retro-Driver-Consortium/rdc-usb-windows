/* The test build's controller hold, used only where the package's
   rdcuxhci.sys is the QEMU flavour (stage.py checks the in-image marker
   RDCUXHCI_FLAVOUR_QEMU). Nothing here is invented driver behaviour: fault
   0x23 RENDEZVOUS of xhci_inj.h (E:/rdc-usb-wt/treefreeze
   out/tree/stage/include/xhci_inj.h:174-185; src/wdm/rdcu_hcd_inj.c reads
   RdcUsbQemuInject from the controller's driver key on 98 SE about once a
   second). Point 1 holds the controller thread at a cancel's take-off on a
   stream (UAS) endpoint, for at most 60 s, until 23 comes again with arg 0.
   The driver writes "qemu inject: rendezvous reached" on the E9 line; the
   host presses F12 when it reads that line, and this side releases 20 s
   later. If no rendezvous is reached the hold is reported as missed: the
   verdict then reads the unheld case only. Only the main thread writes the
   journal. */
#define HOLD_POINT    1UL
#define HOLD_MS       20000UL
#define HOLD_WAIT_MS  90000UL

static HANDLE hold_job;
static volatile LONG hold_entered, hold_status = -1;
static DWORD hold_arm_tick, hold_enter_tick, hold_release_tick;

static LONG set_inject(DWORD value)
{
    HKEY key;
    LONG status = RegOpenKeyExA(HKEY_LOCAL_MACHINE, controller_class, 0, KEY_SET_VALUE, &key);
    if (status == ERROR_SUCCESS) {
        status = RegSetValueExA(key, "RdcUsbQemuInject", 0, REG_DWORD, (BYTE *)&value,
                                sizeof(value));
        RegCloseKey(key);
    }
    return status;
}

static DWORD WINAPI hold_watch(void *unused)
{
    DWORD start = GetTickCount();
    (void)unused;
    GetAsyncKeyState(VK_F12);
    while (GetTickCount() - start < HOLD_WAIT_MS) {
        if (GetAsyncKeyState(VK_F12) & 0x8001) {
            hold_enter_tick = GetTickCount();
            InterlockedExchange((LPLONG)&hold_entered, 1);
            Sleep(HOLD_MS);
            break;
        }
        Sleep(30);
    }
    /* Release when held; disarm when never reached (arg 0, sequence 2). */
    InterlockedExchange((LPLONG)&hold_status, set_inject(0x02230000UL));
    hold_release_tick = GetTickCount();   /* stamped after the registry write */
    return 0;
}

static int arm_hold(void)
{
    DWORD thread;
    LONG status;
    if (!*controller_class) {
        emit("E0 GUIEJ ERROR %lu hold: no RDC controller driver key found", GetTickCount());
        return 0;
    }
    status = set_inject(0x01230000UL | HOLD_POINT);
    hold_arm_tick = GetTickCount();
    emit("E0 GUIEJ HOLD_ARM %lu point=%lu rc=%ld key=%s", hold_arm_tick, HOLD_POINT, status,
         controller_class);
    if (status != ERROR_SUCCESS)
        return 0;
    hold_job = CreateThread(NULL, 0, hold_watch, NULL, 0, &thread);
    if (!hold_job) {
        set_inject(0x02230000UL);
        return 0;
    }
    /* The trigger reader polls about once a second; let it latch the arm. */
    Sleep(1500);
    return 1;
}

static void finish_hold(void)
{
    if (!hold_job)
        return;
    if (WaitForSingleObject(hold_job, HOLD_WAIT_MS + HOLD_MS + 10000) != WAIT_OBJECT_0) {
        emit("E0 GUIEJ ERROR %lu hold release did not finish", GetTickCount());
    } else {
        if (hold_entered)
            emit("E0 GUIEJ HOLD_ENTER %lu", hold_enter_tick);
        else
            emit("E0 GUIEJ HOLD_MISSED %lu no rendezvous receipt within %lu ms", hold_release_tick,
                 HOLD_WAIT_MS);
        emit("E0 GUIEJ HOLD_RELEASE %lu rc=%ld", hold_release_tick, hold_status);
    }
    CloseHandle(hold_job);
    hold_job = NULL;
}
