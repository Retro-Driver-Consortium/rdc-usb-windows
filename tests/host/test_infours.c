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

/* The IOS child install sections used by rdcuasio.inf and rdcumsio.inf. */
static const char uas_bridge[] =
    "[Version]\r\nSignature=\"$CHICAGO$\"\r\nClass=Storage\r\nProvider=%P%\r\n"
    "[Manufacturer]\r\n%P%=Models\r\n[Models]\r\nIOS=Child,RDCUUAS\\IosDisk\r\n"
    "[Child]\r\nCopyFiles=Child.Copy\r\nAddReg=Child.AddReg\r\n"
    "[Child.Copy]\r\nRDCUASIO.PDR\r\n"
    "[Child.AddReg]\r\nHKR,,DevLoader,,*IOS\r\nHKR,,PortDriver,,RDCUASIO.PDR\r\n"
    "[Strings]\r\nP=\"Retro Driver Consortium\"\r\n";

static const char bot_parent[] =
    "[Version]\r\nProvider=\"Retro Driver Consortium\"\r\n"
    "[RdcuMsc.AddReg]\r\nHKR,,NTMPDriver,,rdcumsc.sys\r\n";
static const char bot_bridge[] =
    "[Version]\r\nSignature=\"$CHICAGO$\"\r\nClass=Storage\r\nProvider=%P%\r\n"
    "[Manufacturer]\r\n%P%=Models\r\n[Models]\r\nIOS=Child,RDCUMS\\GenDisk\r\n"
    "[Child]\r\nCopyFiles=Child.Copy\r\nAddReg=Child.AddReg\r\n"
    "[Child.Copy]\r\nRDCUMSIO.PDR\r\n"
    "[Child.AddReg]\r\nHKR,,DevLoader,,*IOS\r\nHKR,,PortDriver,,RDCUMSIO.PDR\r\n"
    "[Strings]\r\nP=\"Retro Driver Consortium\"\r\n";

static const char foreign_bridge[] =
    "[Version]\r\nProvider=%P%\r\n"
    "[Child.AddReg]\r\nHKR,,PortDriver,,RDCUASIO.PDR\r\n"
    "[Strings]\r\nP=\"Yeo Kheng Meng\"\r\n";

static const char other_bridge[] =
    "[Version]\r\nProvider=%P%\r\n"
    "[Child.AddReg]\r\nHKR,,PortDriver,,OTHER.PDR\r\n"
    "[Strings]\r\nP=\"Retro Driver Consortium\"\r\n";

static void helper_restart(void)
{
    static const INST_HLPR_STATE absent = { 0, 0, INST_HLPR_UNREAD, 0, 0, "" };
    static const INST_HLPR_STATE misconfigured = { 1, 0, INST_HLPR_STOPPED, 1, 1, "old" };
    static const INST_HLPR_STATE missingImage = { 1, 1, INST_HLPR_STOPPED, 0, 0, "" };
    static const INST_HLPR_STATE stopped = { 1, 1, INST_HLPR_STOPPED, 1, 1, "old" };
    static const INST_HLPR_STATE running = { 1, 1, INST_HLPR_RUNNING, 1, 1, "old" };
    static const INST_HLPR_STATE updated = { 1, 1, INST_HLPR_RUNNING, 1, 1, "new" };
    int line;

    CHECK_EQ(inst_hlpr_restart(&absent, &stopped, 0, 0), INST_HLPR_LOAD,
             "partially successful first install still needs the helper");
    CHECK_EQ(inst_hlpr_restart(&misconfigured, &stopped, 0, 0), INST_HLPR_LOAD,
             "repairing the boot configuration requires a restart");
    CHECK_EQ(inst_hlpr_restart(&missingImage, &stopped, 0, 0), INST_HLPR_LOAD,
             "restoring the missing image of a stopped helper requires a restart");
    CHECK_EQ(inst_hlpr_restart(&stopped, &stopped, 0, 1), INST_HLPR_LOAD,
             "a device installed with an unchanged stopped helper needs a restart");
    CHECK_EQ(inst_hlpr_restart(&running, &running, 0, 1), INST_HLPR_UNCHANGED,
             "reinstall with the same helper running has no helper restart");
    CHECK_EQ(inst_hlpr_restart(&running, &updated, 0, 1), INST_HLPR_REPLACE,
             "replacing the running helper image requires a restart");
    CHECK_EQ(inst_hlpr_restart(&stopped, &stopped, 1, 1),
             INST_HLPR_LOAD | INST_HLPR_REPLACE,
             "a device can need both a load and a queued image replacement");
    CHECK(inst_hlpr_pending_device(INST_INF_XHCI, 1, INST_DN_HAS_PROBLEM, 28UL),
          "a bound unstarted controller can wait for the helper at Code 28");
    CHECK(!inst_hlpr_pending_device(INST_INF_XHCI, 0, INST_DN_HAS_PROBLEM, 28UL),
          "Code 28 without the intended binding is an install failure");
    CHECK(!inst_hlpr_pending_device(INST_INF_XHCI, 1, INST_DN_HAS_PROBLEM, 52UL),
          "upgrade readback cannot defer Code 52 for the helper");
    CHECK(inst_hlpr_pending_device(INST_INF_XHCI, 1, 0, 0),
          "a bound controller waiting to start can have no problem code");
    CHECK(!inst_hlpr_pending_device(INST_INF_XHCI, 1, INST_DN_STARTED, 0),
          "a started controller must pass the normal result checks");
    CHECK_EQ(inst_final_hlpr(1, 0, INST_EXIT_DONE, 0, &line), INST_EXIT_DONE,
             "completed same-boot reinstall does not force a restart");
    CHECK_EQ(line, INST_FINAL_DONE, "same-boot reinstall's finish line");
    CHECK_EQ(inst_final_hlpr(1, 0, INST_EXIT_RESTART, 0, &line), INST_EXIT_RESTART,
             "Setup still honors an explicit Windows or upgrade restart");
    CHECK_EQ(line, INST_FINAL_RESTART, "explicit restart's finish line");
    CHECK_EQ(inst_final_hlpr(0, 0, INST_EXIT_RESTART, 1, &line), INST_EXIT_RESTART,
             "a no-change rerun keeps the helper restart");
    CHECK_EQ(line, INST_FINAL_RESTART, "same-boot rerun's finish line");
    CHECK_EQ(inst_final_hlpr(1, 0, INST_EXIT_STEPS, 1, &line), INST_EXIT_STEPS,
             "an unfinished run keeps its steps");
}

static int inf_line_is(const char *inf, const char *section, const char *want)
{
    const char *p = inst_inf_section(inf, section);
    char line[256];

    while (p != NULL && (p = inst_inf_line(p, line, sizeof(line))) != NULL) {
        if (inst_eq(line, want)) {
            return 1;
        }
    }
    return 0;
}

static void helper_inf(const char *path, const char *manufacturer,
                       const char *base, const char *const *decorations,
                       const char *const *sections, unsigned int count,
                       const char *copyEntry)
{
    static char inf[65536];
    char model[64], install[64], services[64], line[256];
    const char *p;
    unsigned int i, models;
    size_t n;
    FILE *f = fopen(path, "rb");

    CHECK(f != NULL, "staged helper-bearing INF opens");
    if (f == NULL) {
        return;
    }
    n = fread(inf, 1, sizeof(inf) - 1, f);
    CHECK(feof(f) && !ferror(f), "INF read in full");
    fclose(f);
    inf[n] = '\0';

    CHECK(inf_line_is(inf, "Manufacturer", manufacturer), "x86 model decorations");
    for (i = 0; i < count; i++) {
        sprintf(model, "%s%s", base, decorations[i]);
        sprintf(install, "%s.NTx86", sections[i]);
        p = inst_inf_section(inf, model);
        models = 0;
        while (p != NULL && (p = inst_inf_line(p, line, sizeof(line))) != NULL) {
            char *eq = strchr(line, '=');
            char *comma = eq != NULL ? strchr(eq, ',') : NULL;

            if (comma != NULL && inst_starts(comma + 1, "PCI\\")) {
                *comma = '\0';
                CHECK(inst_eq(eq + 1, sections[i]), "x86 model maps to its install section");
                models++;
            }
        }
        CHECK(models != 0, "model section contains hardware IDs");
        p = inst_inf_section(inf, install);
        CHECK(p != NULL, "x86 install section exists");
        CHECK(!inf_line_is(inf, install, "Reboot"), "x86 install section has no Reboot");
        models = 0;
        while (p != NULL && (p = inst_inf_line(p, line, sizeof(line))) != NULL) {
            if (inst_starts(line, "CopyFiles=") && strstr(line, ",XhciHlpr.CopyFiles")) {
                models++;
            }
        }
        CHECK_EQ(models, 1, "x86 install section copies the boot helper");
        sprintf(services, "%s.NTx86.Services", sections[i]);
        CHECK(inf_line_is(inf, services, "AddService=rdcuhlpr,,XhciHlpr.AddService"),
              "x86 install section adds the helper service");
    }
    CHECK(inf_line_is(inf, "XhciHlpr.CopyFiles", copyEntry), "helper image in copy section");
    CHECK(inf_line_is(inf, "XhciHlpr.AddService", "StartType=0"), "helper is boot-start");
}

static void helper_infs(void)
{
    static const char *const xhciDecorations[] = { "", ".NTx86.5.1", ".NTx86.6.0" };
    static const char *const xhciSections[] = { "Xhci.Dev", "Xhci.Dev5", "Xhci.Dev6" };
    static const char *const cmDecorations[] = { "", ".NTx86.6.0" };
    static const char *const cmSections[] = { "Cm.Dev", "Cm.Dev6" };

    helper_inf("../wdm/rdcuxhci.inf", "%Mfg%=XhciModels,NTx86.5.1,NTx86.6.0",
               "XhciModels", xhciDecorations, xhciSections, 3,
               "rdcuhlpr.sys,,rdcuhlpr.tmp,0x00000020");
    helper_inf("../include/cm/rdcucm.inf", "%Mfg%=CmModels,NTx86.6.0",
               "CmModels", cmDecorations, cmSections, 2,
               "rdcuhlpr.sys,,,0x00000020");
}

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
    CHECK(inst_inf_is_ours_9x_sweep(ours) && inst_inf_is_ours_9x_sweep(ntmp),
          "the 9x sweep still accepts owned AddService and NTMPDriver entries");
    CHECK(inst_inf_is_ours_9x_sweep(uas_bridge), "the 9x sweep accepts the UAS bridge");
    CHECK(!inst_inf_is_ours(uas_bridge), "the general check excludes the UAS bridge");
    CHECK(inst_inf_is_ours_9x_sweep(bot_bridge), "the 9x sweep accepts the BOT bridge");
    CHECK(inst_inf_is_ours_9x_sweep(bot_parent) && !inst_inf_is_ours(bot_parent),
          "the 9x sweep alone accepts the storage driver's own INF");
    CHECK(!inst_inf_is_ours(bot_bridge), "the general check excludes the BOT bridge");
    CHECK(!inst_inf_is_ours_9x_sweep(foreign_bridge),
          "the 9x sweep rejects the bridge filename with xHCI98's provider");
    CHECK(!inst_inf_is_ours_9x_sweep(other_bridge),
          "the 9x sweep rejects another port driver with this project's provider");
    helper_restart();
    helper_infs();
    printf("test_infours: %d checks, %d failures\n", checks, failures);
    return failures != 0;
    }
}
