/*
 * hcd_enum.c - root ports and enumeration on the controller thread
 * (roadmap-hcd.md tasks 26-A.3 and 26-A.4; design record 13 sections 5.3,
 * 10.2).
 *
 * The thread takes the ports the event DPC marked changed (hcd_dev.c,
 * XhciRootHubPortEvent), reads each one's PORTSC, acknowledges its change
 * bits, and feeds the port's state machine (xhci_enum.c) a connect or a
 * disconnect. Each action the machine asks for is carried out here, waited
 * for, and its outcome fed back as the next event, until the machine asks for
 * nothing. Commands are waited for on the device layer's completion event;
 * EP0 control transfers on the transfer completion the device layer matches
 * by slot and endpoint (hcd_dev.c).
 *
 * The speed is the port's own, carried into the Slot Context and onward:
 * there is no High-Speed lie and no SET_ADDRESS (section 5.3). Two
 * vocabularies, kept apart (Phase 29; the split 27-A.3 makes for the
 * endpoint rules): the raw PSIV the port reported goes into the Slot
 * Context, and the class the controller's PSI table decodes it to - as its
 * default ID - is what the enumeration machine and every rule are given.
 *
 * SuperSpeed root ports (tasks 29-A.1 to 29-A.3): a USB3 protocol port is
 * powered and served like a USB 2.0 one, with its link judged by
 * xhci_link.c - SS.Inactive and Compliance Mode recovered with a bounded
 * number of warm resets and then given up (the device appears on its USB
 * 2.0 companion, 29-A.5's passive fallback, counted), the enumeration's own
 * reset hot from U0 and warm otherwise - and its device addressed at EP0
 * 512 with its BOS descriptor read. A SuperSpeed hub is brought up as any
 * hub is (30-A.1): hcd_hub.c takes it, and its USB3 half's class requests
 * are hcd_sshub.c's.
 *
 * Timings, section 10.2: attach debounce 100 ms (TATTDB), the reset timed by
 * the xHC and waited for up to 500 ms, reset recovery 10 ms (TRSTRCY),
 * SetAddress recovery 2 ms (TDSETADDR).
 *
 * The core's 4 KiB control scratch (HCD_SCRATCH_CONTROL_BYTES) is
 * followed by hub status reports. During enumeration, configuration
 * reads above 4 KiB use the core's on-demand ConfigDma block
 * (xhci_enumctl.c).
 * The core refuses configuration reads of 64 KiB and above
 * (HCD_CONFIG_DMA_BYTES).
 *
 * The ports of the hubs inside the bus (27-A.1, hcd_hub.c) run the same
 * machine: their debounce and reset are the hub's class requests, their
 * devices are placed by the topology graph (HcdHubPlace) and addressed with
 * that place in the Slot Context, and a hub that reaches Present is brought
 * up by the bus and gets no PDO. A device that leaves goes by one teardown
 * whatever the cause (hcdSubtreeGo; section 10.5): a hub takes its subtree
 * with it, every device below frozen and its PDOs reported missing, its
 * running endpoints stopped and its URBs taken off the rings and held on its
 * PDO while its slot is still enabled, then its slot disabled before the
 * hub's own (leaf first), and the port the hub sat on waits until PnP has
 * deleted every PDO of the subtree (hcdPortQuiet).
 *
 * IRQL: PASSIVE_LEVEL (the controller thread), except where a function says
 * otherwise.
 *
 * The enumeration above is rdc-usb-core's since its record 0050's pair 4
 * (its src/xhci/xhci_enumctl.c). The function below supplies the resume
 * keep's observation of a device's PDOs under the PDO list lock.
 *
 * Lock statements: a lock here is a spin lock or a lock of the contract. The
 * power gate (the controller thread's work pass) and the door gate (start and
 * stop) are events: a caller may hold one across a call that says no lock is
 * held, and a function says where it must run under one or outside it.
 */

#if defined(RDCU_CLIENTSTATE_HOST)
#include "test_hcd_clientstate.h"
#else
#include "rdcu_hcd.h"
#include "xhci_hw.h"
#include "hcd_svc.h"
#include "xhci_xfer.h"
#include "xhci_enum.h"
#include "xhci_xport.h"
#include "xhci_dbg.h"
#endif

/* Observe the device's PDOs for the keep verdicts (core record 0082).
 * The controller thread protects the record-keyed lookup before the list
 * hold, including when the slot changes or is gone.
 * IRQL: PASSIVE_LEVEL on the controller thread, power gate held, no spin
 * or contract lock held. Takes only PdoListLock at DISPATCH_LEVEL for the
 * sibling scan and releases it before returning. Does not wait. */
RDCU_U32 RdcuSvcDevClientState(RDCU_HOST *host, RDCU_DEV *handle)
{
    PHCD_CONTROLLER hc = (PHCD_CONTROLLER)host;
    PHCD_USB_DEVICE dev = RdcuXhciDev(handle);
    PHCD_DEVICE_PDO pdo;
    PDEVICE_OBJECT obj;
    KIRQL oldIrql;
    RDCU_U32 flags;

    if (dev == NULL) {
        return RDCU_DEV_CLIENT_BUSY;
    }
    flags = 0;
    obj = HcdDevicePdoOf(dev);
    if (obj != NULL) {
        flags |= RDCU_DEV_CLIENT_STARTED;
        KeAcquireSpinLock(&hc->PdoListLock, &oldIrql);
        for (pdo = (PHCD_DEVICE_PDO)obj->DeviceExtension; pdo != NULL;
             pdo = pdo->Sibling) {
            if (!pdo->Listed || !pdo->Reported || pdo->Surprised ||
                pdo->RemoveReceived || pdo->ParentLetGo || pdo->Closing ||
                pdo->Dormant || pdo->Common.PnpState != HCD_PNP_STARTED) {
                flags &= ~RDCU_DEV_CLIENT_STARTED;
            }
            if (pdo->WaitWakeIrp != NULL || pdo->FwArmed || pdo->ArmNow) {
                flags |= RDCU_DEV_CLIENT_SUSPENDED;
            }
            if (pdo->UrbsPending != 0) {
                flags |= RDCU_DEV_CLIENT_BUSY;
                XHCI_DBG_VALUE("hcd: resume keep, a PDO's URBs pending",
                               (ULONG)pdo->UrbsPending);
            }
        }
        KeReleaseSpinLock(&hc->PdoListLock, oldIrql);
    }
    return flags;
}
