/* Design record 0102: display the device reported by the CM networking query. */

#include <stdio.h>
#include <string.h>
#include "../include/cm/rdcu_cm_qnetb.h"
#include "../tree/rdcu_tr_net.h"
#include "test_harness.h"

static UCHAR ans[CM_QN_MAX_BYTES];
static char textBuf[4096];

static ULONG build(ULONG state, ULONG linkCount)
{
    CM_QN_IN in;
    CM_QN_LINK_IN links[2];

    memset(&in, 0, sizeof(in));
    memset(links, 0, sizeof(links));
    in.State = state;
    if (state != CM_QN_STATE_OFF) {
        in.NetValue = 1;
        in.Flags = CM_QN_F_PDO;
    }
    if (state == CM_QN_STATE_UP || state == CM_QN_STATE_WAITING) {
        in.Flags |= CM_QN_F_OPEN;
    }
    if (state == CM_QN_STATE_UP) {
        in.Link = 1;
        in.Flags |= CM_QN_F_UP;
    }

    links[0].Link = 1;
    links[0].Flags = CM_QN_LF_UUID | CM_QN_LF_BLOCK | CM_QN_LF_USB4NET |
                     CM_QN_LF_SERVICE;
    links[0].DiscState = 6;
    links[0].NetState = 2;
    links[0].VendorId = 0x1D6B;
    links[0].VendorText = "Linux";
    links[0].DeviceText = "usb4-peer";
    links[0].Uuid[0] = 0x67452301UL;
    links[0].Uuid[1] = 0xEFCDAB89UL;
    links[1].Link = 2;
    links[1].Flags = CM_QN_LF_UUID | CM_QN_LF_BLOCK | CM_QN_LF_USB4NET;
    links[1].DiscState = 6;
    links[1].NetState = 2;
    links[1].VendorId = 0x8086;
    links[1].VendorText = "Intel";
    links[1].DeviceText = "other-peer";
    links[1].Uuid[0] = 0x76543210UL;
    links[1].Uuid[1] = 0xFEDCBA98UL;
    in.Links = links;
    in.LinkCount = linkCount;
    return CmNetQueryBuild(ans, sizeof(ans), &in);
}

static const char name[] = "Thunderbolt Networking (RDC)";
static const char id[] = "RDCUCM\\TBNET";

static void test_inf(const char *path)
{
    FILE *inf = fopen(path, "rb");
    char line[256], desc[128];
    char *comma, *eol;
    int descFound = 0, models = 0, matching = 0;
    CHECK(inf != NULL, path);
    if (!inf) return;
    sprintf(desc, "NetDesc=\"%s\"", name);
    while (fgets(line, sizeof(line), inf)) {
        eol = strpbrk(line, "\r\n");
        if (eol) *eol = '\0';
        if (strcmp(line, desc) == 0) descFound = 1;
        if (strncmp(line, "%NetDesc%=", 10) == 0) {
            ++models;
            comma = strchr(line, ',');
            if (comma && strcmp(comma + 1, id) == 0) ++matching;
        }
    }
    fclose(inf);
    CHECK(descFound && models > 0 && models == matching, path);
}

static void test_device(void)
{
    TR_QNET q;
    TR_TEXT t;
    ULONG n;

    n = build(CM_QN_STATE_UP, 2);
    CHECK_EQ(tr_qnet_parse(ans, n, &q), 1, "parse bound device and links");
    tr_text_init(&t, textBuf, sizeof(textBuf));
    tr_qnet_text(&t, &q, 0, NULL, 0);
    CHECK(strstr(textBuf, name) != NULL &&
          strstr(textBuf, id) != NULL, "device on the active link");
    CHECK(strstr(textBuf, "carries the network") != NULL &&
          strstr(textBuf, "usb4-peer") != NULL &&
          strstr(textBuf, "01234567-89AB-CDEF") != NULL,
          "state and peer identity on the active link");
    tr_text_init(&t, textBuf, sizeof(textBuf));
    tr_qnet_text(&t, &q, 1, NULL, 0);
    CHECK(strstr(textBuf, "other-peer") != NULL &&
          strstr(textBuf, "10325476-98BA-DCFE") != NULL,
          "peer identity on the non-service link");
    CHECK(strstr(textBuf, name) == NULL &&
          strstr(textBuf, id) == NULL, "no device on the non-service link");

    n = build(CM_QN_STATE_WAITING, 0);
    CHECK_EQ(tr_qnet_parse(ans, n, &q), 1, "parse open without client statistics");
    tr_text_init(&t, textBuf, sizeof(textBuf));
    tr_qnet_text(&t, &q, -1, NULL, 0);
    CHECK(strstr(textBuf, name) != NULL &&
          strstr(textBuf, "no other computer connected") != NULL &&
          strstr(textBuf, "CM service:           not open") == NULL,
          "bound device remains when the cable is out");

    n = build(CM_QN_STATE_NO_DRIVER, 0);
    CHECK_EQ(tr_qnet_parse(ans, n, &q), 1, "parse published PDO");
    tr_text_init(&t, textBuf, sizeof(textBuf));
    tr_qnet_text(&t, &q, -1, NULL, 0);
    CHECK(strstr(textBuf, name) != NULL &&
          strstr(textBuf, "CM service:           not open") != NULL, "unbound PDO");

    n = build(CM_QN_STATE_OFF, 0);
    CHECK_EQ(tr_qnet_parse(ans, n, &q), 1, "parse absent PDO");
    tr_text_init(&t, textBuf, sizeof(textBuf));
    tr_qnet_text(&t, &q, -1, NULL, 0);
    CHECK(strstr(textBuf, name) == NULL &&
          strstr(textBuf, "not published") != NULL, "no PDO");
}

int main(void)
{
    RdcuHostNoDialogs();
    test_inf("../winwdm/rdcunet.inf");
    test_inf("../winwdm/rdcunet-amd64.inf");
    test_inf("../winwdm/rdcunetw.inf");
    test_device();
    printf("test_trnet_device: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
