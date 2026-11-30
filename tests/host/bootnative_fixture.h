/* Synthetic amd64 BOOT, native PE and installed storage recipe inputs.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
static const char inf64[] =
    "[Version]\nClassGUID=" NATIVE_USB_CLASS "\nCatalogFile=RDCUXHCI.CAT\nProvider=%Provider%\n"
    "[Strings]\nProvider=\"Retro Driver Consortium\"\n"
    "[Manufacturer]\n%Mfg%=XhciModels,NTamd64,NTamd64.6.0\n"
    "[XhciModels.NTamd64]\n%XhciDesc%=Xhci.Dev,PCI\\CC_0C0330\n"
    "%RootHubDesc%=RootHub.Dev,USB\\RDCUXHCI_ROOT_HUB\n"
    "%HubDesc%=Hub.Dev,USB\\RDCUXHCI_HUB\n%Hub30Desc%=Hub.Dev,USB\\RDCUXHCI_HUB30\n"
    "%CompositeDesc%=Comp.Dev,USB\\RDCUXHCI_COMPOSITE\n"
    "[Xhci.Dev.NTamd64.Services]\nAddService=rdcuxhci,0x00000002,Xhci.AddService\n"
    "[RootHub.Dev.NTamd64.Services]\nAddService=rdcuxhci,0x00000002,Xhci.AddService\n"
    "[Hub.Dev.NTamd64.Services]\nAddService=rdcuxhci,0x00000002,Xhci.AddService\n"
    "[Comp.Dev.NTamd64.Services]\nAddService=rdcuxhci,0x00000002,Xhci.AddService\n"
    "[Xhci.AddService]\nServiceType=1\nStartType=3\nErrorControl=1\n"
    "ServiceBinary=%12%\\rdcuxhci.sys\nLoadOrderGroup=Base\n";

static const char oem64[] =
    "[Defaults]\nscsi=RDCUXHCI\n"
    "[Files.scsi.RDCUXHCI]\ndriver=d1,rdcuxhci.sys,rdcuxhci\n"
    "inf=d1,rdcuxhci.inf\ncatalog=d1,rdcuxhci.cat\n"
    "[HardwareIds.scsi.RDCUXHCI]\nid=\"PCI\\CC_0C0330\",\"rdcuxhci\"\n"
    "id=\"USB\\RDCUXHCI_ROOT_HUB\",\"rdcuxhci\"\nid=\"USB\\RDCUXHCI_HUB\",\"rdcuxhci\"\n"
    "id=\"USB\\RDCUXHCI_HUB30\",\"rdcuxhci\"\nid=\"USB\\RDCUXHCI_COMPOSITE\",\"rdcuxhci\"\n";

static const char storage64[] =
    "[Version]\nClassGUID=" NATIVE_USB_CLASS "\n"
    "[Manufacturer]\n%Generic.Mfg%=Generic,NTamd64\n"
    "[Generic.NTamd64]\n%Disk%=USBSTOR_BULK,USB\\Class_08&SubClass_06&Prot_50\n"
    "[USBSTOR_BULK.NT.Services]\nAddService=USBSTOR,0x00000002,USBSTOR.AddService\n"
    "[USBSTOR.AddService]\nServiceType=1\nStartType=3\nErrorControl=1\n"
    "ServiceBinary=%12%\\USBSTOR.SYS\n";

static void fixture32(unsigned char *p, unsigned x)
{
    p[0] = (unsigned char)x;
    p[1] = (unsigned char)(x >> 8);
    p[2] = (unsigned char)(x >> 16);
    p[3] = (unsigned char)(x >> 24);
}

static void fixtureWide(unsigned char *p, const char *text)
{
    while (*text) {
        *p = (unsigned char)*text++;
        p += 2;
    }
}

static void image64(unsigned char image[1024])
{
    unsigned char *pe = image + 64, *opt = pe + 24, *section = opt + 128;
    memset(image, 0, 1024);
    memcpy(image, "MZ", 2);
    fixture32(image + 60, 64);
    memcpy(pe, "PE\0\0\x64\x86\1\0", 8);
    pe[20] = 128;
    opt[0] = 0x0b;
    opt[1] = 2;
    opt[68] = 1;
    fixture32(opt + 108, 2);
    fixture32(opt + 120, 0x1000);
    fixture32(opt + 124, 40);
    fixture32(section + 12, 0x1000);
    fixture32(section + 16, 512);
    fixture32(section + 20, 512);
    fixture32(image + 512, 0x1040);
    fixture32(image + 524, 0x1030);
    memcpy(image + 560, "ntoskrnl.exe", sizeof("ntoskrnl.exe"));
    fixture32(image + 576, 0x1050);
    memcpy(image + 594, "MmGetSystemRoutineAddress", sizeof("MmGetSystemRoutineAddress"));
    fixtureWide(image + 640, "\\Registry\\Machine\\SYSTEM\\CurrentControlSet\\Services\\usbstor");
    fixtureWide(image + 800, "IoRegisterShutdownNotification");
}
