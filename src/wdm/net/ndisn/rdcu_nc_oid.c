#include "rdcu_nc_priv.h"
#include "rdcu_nc_oid.h"

static const RDCU_U32 ncOids[] = {
    NC_OID_GEN_SUPPORTED_LIST,
    NC_OID_GEN_HARDWARE_STATUS,
    NC_OID_GEN_MEDIA_SUPPORTED,
    NC_OID_GEN_MEDIA_IN_USE,
    NC_OID_GEN_MAXIMUM_LOOKAHEAD,
    NC_OID_GEN_MAXIMUM_FRAME_SIZE,
    NC_OID_GEN_LINK_SPEED,
    NC_OID_GEN_TRANSMIT_BUFFER_SPACE,
    NC_OID_GEN_RECEIVE_BUFFER_SPACE,
    NC_OID_GEN_TRANSMIT_BLOCK_SIZE,
    NC_OID_GEN_RECEIVE_BLOCK_SIZE,
    NC_OID_GEN_VENDOR_ID,
    NC_OID_GEN_VENDOR_DESCRIPTION,
    NC_OID_GEN_CURRENT_PACKET_FILTER,
    NC_OID_GEN_CURRENT_LOOKAHEAD,
    NC_OID_GEN_DRIVER_VERSION,
    NC_OID_GEN_MAXIMUM_TOTAL_SIZE,
    NC_OID_GEN_MAC_OPTIONS,
    NC_OID_GEN_VENDOR_DRIVER_VERSION,
    NC_OID_GEN_XMIT_OK,
    NC_OID_GEN_RCV_OK,
    NC_OID_GEN_XMIT_ERROR,
    NC_OID_GEN_RCV_ERROR,
    NC_OID_GEN_RCV_NO_BUFFER,
    NC_OID_802_3_PERMANENT_ADDRESS,
    NC_OID_802_3_CURRENT_ADDRESS,
    NC_OID_802_3_MULTICAST_LIST,
    NC_OID_802_3_MAXIMUM_LIST_SIZE,
    NC_OID_802_3_MAC_OPTIONS,
    NC_OID_802_3_RCV_ERROR_ALIGNMENT,
    NC_OID_802_3_XMIT_ONE_COLLISION,
    NC_OID_802_3_XMIT_MORE_COLLISIONS
};

/* Any IRQL. The core lock is held if either operand is shared state. */
static void ncOidCopy(void *dst, const void *src, RDCU_U32 len)
{
    RDCU_U8 *to = dst;
    const RDCU_U8 *from = src;

    while (len--) {
        *to++ = *from++;
    }
}

/* <= DISPATCH_LEVEL. Takes the core lock; none held at entry. */
RDCU_U32 RdcuNcQuery(RDCU_NC *nc, RDCU_U32 oid, void *buf, RDCU_U32 buflen,
                     RDCU_U32 *written, RDCU_U32 *needed)
{
    static const char vendor[] = "Thunderbolt networking (RDC)";
    static const RDCU_U16 version = 0x0300;
    RDCU_U32 len = sizeof(RDCU_U32);
    RDCU_U32 value = 0;
    const void *src = &value;

    *written = 0;
    *needed = 0;
    NcLock(nc);
    switch (oid) {
    case NC_OID_GEN_SUPPORTED_LIST:
        src = ncOids;
        len = sizeof(ncOids);
        break;
    case NC_OID_GEN_HARDWARE_STATUS: /* NdisHardwareStatusReady */
    case NC_OID_GEN_MEDIA_SUPPORTED: /* NdisMedium802_3 */
    case NC_OID_GEN_MEDIA_IN_USE:
    case NC_OID_802_3_MAC_OPTIONS: /* No Ethernet priority support. */
    case NC_OID_802_3_RCV_ERROR_ALIGNMENT:
    case NC_OID_802_3_XMIT_ONE_COLLISION:
    case NC_OID_802_3_XMIT_MORE_COLLISIONS:
        break;
    case NC_OID_GEN_MAXIMUM_LOOKAHEAD:
    case NC_OID_GEN_MAXIMUM_FRAME_SIZE:
        value = NET_MTU_DEFAULT;
        break;
    case NC_OID_GEN_MEDIA_CONNECT_STATUS:
        value = nc->Link.LinkUp ? 0 : 1;
        break;
    case NC_OID_GEN_LINK_SPEED:
        value = nc->Link.Mbps ? nc->Link.Mbps * 10000UL : 1000000UL;
        break;
    case NC_OID_GEN_TRANSMIT_BUFFER_SPACE:
    case NC_OID_GEN_RECEIVE_BUFFER_SPACE:
        value = NET_SMALL_MAX * NC_DEPTH;
        break;
    case NC_OID_GEN_TRANSMIT_BLOCK_SIZE:
    case NC_OID_GEN_RECEIVE_BLOCK_SIZE:
    case NC_OID_GEN_MAXIMUM_TOTAL_SIZE:
        value = NET_SMALL_MAX;
        break;
    case NC_OID_GEN_VENDOR_ID:
        value = ((RDCU_U32)nc->Link.Mac[0] << 16) |
                ((RDCU_U32)nc->Link.Mac[1] << 8) | nc->Link.Mac[2];
        break;
    case NC_OID_GEN_VENDOR_DESCRIPTION:
        src = vendor;
        len = sizeof(vendor);
        break;
    case NC_OID_GEN_VENDOR_DRIVER_VERSION:
        value = 0x00010000UL;
        break;
    case NC_OID_GEN_CURRENT_PACKET_FILTER:
        value = nc->Filter;
        break;
    case NC_OID_GEN_CURRENT_LOOKAHEAD:
        value = nc->Lookahead;
        break;
    /* Edges override DRIVER_VERSION 0x0300 and NO_LOOPBACK in MAC_OPTIONS. */
    case NC_OID_GEN_DRIVER_VERSION:
        src = &version;
        len = sizeof(version);
        break;
    case NC_OID_GEN_MAC_OPTIONS:
        value = NC_MAC_COPY_LOOKAHEAD_DATA | NC_MAC_RECEIVE_SERIALIZED |
                NC_MAC_TRANSFERS_NOT_PEND | NC_MAC_NO_LOOPBACK;
        break;
    case NC_OID_GEN_XMIT_OK:
        value = nc->Stats.TxOk;
        break;
    case NC_OID_GEN_RCV_OK:
        value = nc->Stats.RxOk;
        break;
    case NC_OID_GEN_XMIT_ERROR:
        value = nc->Stats.TxErr;
        break;
    case NC_OID_GEN_RCV_ERROR:
        value = nc->Stats.RxErr;
        break;
    case NC_OID_GEN_RCV_NO_BUFFER:
        value = nc->Stats.RxNoBuf;
        break;
    case NC_OID_802_3_PERMANENT_ADDRESS:
    case NC_OID_802_3_CURRENT_ADDRESS:
        src = nc->Link.Mac;
        len = sizeof(nc->Link.Mac);
        break;
    case NC_OID_802_3_MULTICAST_LIST:
        src = nc->Multicast;
        len = nc->MulticastBytes;
        break;
    case NC_OID_802_3_MAXIMUM_LIST_SIZE:
        value = NC_MCAST_MAX;
        break;
    default:
        NcUnlock(nc);
        return RDCU_NC_NOT_SUPPORTED;
    }

    if (buflen < len) {
        NcUnlock(nc);
        *needed = len;
        return RDCU_NC_BUF_TOO_SHORT;
    }
    ncOidCopy(buf, src, len);
    NcUnlock(nc);
    *written = len;
    return RDCU_NC_OK;
}

/* <= DISPATCH_LEVEL. Takes the core lock; none held at entry. */
RDCU_U32 RdcuNcSet(RDCU_NC *nc, RDCU_U32 oid, const void *buf, RDCU_U32 buflen,
                   RDCU_U32 *read, RDCU_U32 *needed)
{
    const RDCU_U32 filters = NC_FILTER_DIRECTED | NC_FILTER_MULTICAST |
                             NC_FILTER_ALL_MULTICAST | NC_FILTER_BROADCAST |
                             NC_FILTER_PROMISCUOUS;
    RDCU_U32 value;

    *read = 0;
    *needed = 0;
    switch (oid) {
    case NC_OID_802_3_MULTICAST_LIST:
        if (buflen % 6 != 0) {
            return RDCU_NC_INVALID_LEN;
        }
        if (buflen > sizeof(nc->Multicast)) {
            return NC_STATUS_MULTICAST_FULL;
        }
        NcLock(nc);
        ncOidCopy(nc->Multicast, buf, buflen);
        nc->MulticastBytes = buflen;
        NcUnlock(nc);
        *read = buflen;
        return RDCU_NC_OK;

    case NC_OID_GEN_CURRENT_PACKET_FILTER:
    case NC_OID_GEN_CURRENT_LOOKAHEAD:
        if (buflen < sizeof(value)) {
            *needed = sizeof(value);
            return RDCU_NC_INVALID_LEN;
        }
        ncOidCopy(&value, buf, sizeof(value));
        if (oid == NC_OID_GEN_CURRENT_LOOKAHEAD && value > NET_MTU_DEFAULT) {
            return RDCU_NC_INVALID_DATA;
        }
        if (oid == NC_OID_GEN_CURRENT_PACKET_FILTER && (value & ~filters)) {
            return RDCU_NC_NOT_SUPPORTED;
        }
        NcLock(nc);
        if (oid == NC_OID_GEN_CURRENT_PACKET_FILTER) {
            nc->Filter = value;
        } else {
            nc->Lookahead = value;
        }
        NcUnlock(nc);
        *read = sizeof(value);
        return RDCU_NC_OK;

    default:
        return RDCU_NC_NOT_SUPPORTED;
    }
}
