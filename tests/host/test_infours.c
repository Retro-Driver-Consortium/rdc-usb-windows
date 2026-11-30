/* test_infours.c - which INFs the installer takes for this project's own
 * (src/installer/rdcu_inst_core.c, inst_inf_is_ours; design record 0002,
 * section 4.4): this project's provider and services are; xHCI98's provider
 * is never, whatever services its INF names. This project's own suite, not
 * one of xHCI98's. */

#include <stdio.h>
#include <string.h>

#include "test_harness.h"
#include "../installer/rdcu_inst_core.h"

static const char ours[] =
    "[Version]\r\nSignature=\"$Windows NT$\"\r\nProvider=%P%\r\n"
    "[Manufacturer]\r\n%P%=M\r\n[M]\r\n%D%=I,PCI\\CC_0C0330\r\n"
    "[I.Services]\r\nAddService=rdcuxhci,0x00000002,S\r\n"
    "[Strings]\r\nP=\"Retro Driver Consortium\"\r\nD=\"x\"\r\n";

static const char xhci98s[] =
    "[Version]\r\nSignature=\"$Windows NT$\"\r\nProvider=%P%\r\n"
    "[Manufacturer]\r\n%P%=M\r\n[M]\r\n%D%=I,PCI\\CC_0C0330\r\n"
    "[I.Services]\r\nAddService=xhci98,0x00000002,S\r\n"
    "[Strings]\r\nP=\"Yeo Kheng Meng\"\r\nD=\"x\"\r\n";

/* xHCI98's provider with this project's service name: still not ours. */
static const char mixed[] =
    "[Version]\r\nSignature=\"$Windows NT$\"\r\nProvider=%P%\r\n"
    "[Manufacturer]\r\n%P%=M\r\n[M]\r\n%D%=I,PCI\\CC_0C0330\r\n"
    "[I.Services]\r\nAddService=rdcuxhci,0x00000002,S\r\n"
    "[Strings]\r\nP=\"Yeo Kheng Meng\"\r\nD=\"x\"\r\n";

/* This project's provider, a service not its own. */
static const char other[] =
    "[Version]\r\nSignature=\"$Windows NT$\"\r\nProvider=%P%\r\n"
    "[Manufacturer]\r\n%P%=M\r\n[M]\r\n%D%=I,PCI\\CC_0C0330\r\n"
    "[I.Services]\r\nAddService=usbxhci,0x00000002,S\r\n"
    "[Strings]\r\nP=\"Retro Driver Consortium\"\r\nD=\"x\"\r\n";

static const char uas[] =
    "[Version]\r\nProvider=%P%\r\n"
    "[Uas.Services]\r\n AddService = \"RDCUAS\",0x00000002,Uas.AddService\r\n"
    "[Strings]\r\nP=\"Retro Driver Consortium\"\r\n";

static const char ntmp[] =
    "[Version]\r\nProvider=%P%\r\n"
    "[Driver.AddReg]\r\nHKR,,NTMPDriver,0,\"rdcuxhci.sys\"\r\n"
    "[Strings]\r\nP=\"Retro Driver Consortium\"\r\n";

int main(void)
{
    RdcuHostNoDialogs();
    {
    CHECK(inst_inf_is_ours(ours), "this project's provider and service: ours");
    CHECK(!inst_inf_is_ours(xhci98s), "xHCI98's provider and service: not ours");
    CHECK(!inst_inf_is_ours(mixed), "xHCI98's provider, this project's service: not ours");
    CHECK(!inst_inf_is_ours(other), "this project's provider, another service: not ours");
    CHECK(inst_inf_is_ours_for(uas, "rdcuas"), "AddService identifies the owned UAS INF");
    CHECK(!inst_inf_is_ours_for(ours, "rdcuas"), "UAS match excludes another owned service");
    CHECK(inst_inf_is_ours(ntmp) && !inst_inf_is_ours_for(ntmp, "rdcuas"),
          "NTMPDriver identifies general ownership without satisfying a service match");
    printf("test_infours: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
