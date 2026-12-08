# mutants.py - the mutation run of this project's usbd.sys (design record 0024,
# section 11): each change below of src/wdm/usbd, made in a copy, must make the
# host suite test_usbd fail, or, for the .def, the .rc and the structures, make
# scripts/build-usbd.ps1 fail.
#
#   python -I tests/usbd/mutants.py <scratch folder> [--core <rdc-usb-core>]
#
# Run from the repository's root. Kits: RDCU_MSVC6 (the suite) and the four
# more build-usbd.ps1 names (the build). The unchanged copy is built and run
# first and must pass. A change whose text is not found once stops the run.
# A suite that does not compile with a change is an error, not a kill; a suite
# that stops on the guard page or runs 60 seconds is a kill.
#
# Exit 0 when every mutant was killed; 1 otherwise.

import os
import shutil
import subprocess
import sys

C = "rdcu_usbd.c"
H = "rdcu_usbd.h"

# name, file, old text, new text, which occurrence (None: must be the only one)
SUITE = [
    ("the step not held to the end", C, "|| p[0] > left) {", ") {"),
    ("the step held one short of the end", C, "p[0] > left", "p[0] >= left"),
    ("a descriptor one past the end taken", C, "p[0] > left", "p[0] > left + 1"),
    ("a length of 1 not stopping", C, "p[0] < 2 ||", "p[0] < 1 ||"),
    ("no bytes left read as a header", C, "left < 2 || ", ""),
    ("a length that wraps taken", C, "if ((RU_UPTR)TotalLength > ~(RU_UPTR)0 - (RU_UPTR)DescriptorBuffer) {", "if (0) {"),
    ("a length one past the last address taken", C, "~(RU_UPTR)0 - (RU_UPTR)DescriptorBuffer) {", "~(RU_UPTR)0 - (RU_UPTR)DescriptorBuffer + 1) {"),
    ("a length to the last address refused", C, "TotalLength > ~", "TotalLength >= ~"),
    # With the wrap refused, a start before the buffer is past every length,
    # so its own test alone is no mutant; with both gone it is.
    ("neither the start nor the length held to the addresses", C,
     " ||\n        (RU_UPTR)StartPosition < (RU_UPTR)DescriptorBuffer) {\n        return NULL;\n    }\n    /* A length that takes the buffer past the last address is no length. */\n    if ((RU_UPTR)TotalLength > ~(RU_UPTR)0 - (RU_UPTR)DescriptorBuffer) {",
     ") {"),
    ("a start past the end taken", C, "if (at > (RU_UPTR)TotalLength) {", "if (0) {"),
    ("the type compared as a byte", C, "(RU_S32)base[at + 1] == DescriptorType", "base[at + 1] == (RU_U8)DescriptorType"),
    ("-1 taken as any type", C, "if ((RU_S32)base[at + 1] == DescriptorType) {", "if (DescriptorType == -1 || (RU_S32)base[at + 1] == DescriptorType) {"),
    ("the search beginning after the start", C, "base[at + 1] == DescriptorType) {", "base[at + 1] == DescriptorType && at != (RU_UPTR)StartPosition - (RU_UPTR)DescriptorBuffer) {"),
    ("wTotalLength's high byte left out", C, "((RU_U32)cfg[RU_CFG_TOTAL_LENGTH + 1] << 8)", "0"),
    ("a short interface descriptor taken", C, "d[0] >= RU_INTERFACE_BYTES &&", "1 &&"),
    ("the number dropped", C, "ruWanted(InterfaceNumber, d[RU_IF_NUMBER]) &&", "1 &&"),
    ("the alternate dropped", C, "ruWanted(AlternateSetting, d[RU_IF_ALTERNATE]) &&", "1 &&"),
    ("the class dropped", C, "ruWanted(InterfaceClass, d[RU_IF_CLASS]) &&", "1 &&"),
    ("the subclass dropped", C, "ruWanted(InterfaceSubClass, d[RU_IF_SUBCLASS]) &&", "1 &&"),
    ("the protocol dropped", C, "ruWanted(InterfaceProtocol, d[RU_IF_PROTOCOL])) {", "1) {"),
    ("-1 a value", C, "want == -1 || want == (RU_S32)have", "want == (RU_S32)have"),
    ("any negative any", C, "want == -1 ||", "want < 0 ||"),
    ("a criterion compared as a byte", C, "want == (RU_S32)have", "(RU_U8)want == have"),
    ("0xFF a number in the older form", C, "InterfaceNumber == 0xFF ? -1 : (RU_S32)InterfaceNumber", "(RU_S32)InterfaceNumber"),
    ("0xFF an alternate in the older form", C, "AlternateSetting == 0xFF ? -1 : (RU_S32)AlternateSetting", "(RU_S32)AlternateSetting"),
    ("no configuration not refused", C, "if (ConfigurationDescriptor == NULL) {\n        return NULL;\n    }\n    total", "total"),
    ("the length through the next interface", C, "if (total != 0 && p[total + 1] == RU_TYPE_INTERFACE) {", "if (0) {"),
    ("the length ending at the first interface", C, "if (total != 0 && p[total + 1]", "if (p[total + 1]"),
    ("BufferEnd one late", C, "left = (RU_U32)((RU_UPTR)BufferEnd - (RU_UPTR)InterfaceDescriptor);", "left = (RU_U32)((RU_UPTR)BufferEnd - (RU_UPTR)InterfaceDescriptor) + 1;"),
    ("BufferEnd before the interface not refused", C, "if (p == NULL || (RU_UPTR)BufferEnd <= (RU_UPTR)InterfaceDescriptor) {", "if (p == NULL) {"),
    ("the reserve counted in Length", C, "urb->Length = (RU_U16)bytes;", "urb->Length = (RU_U16)all;"),
    ("no reserve", C, "all = bytes + RU_RESERVE_BYTES;", "all = bytes;"),
    ("the structure's size in place of the reserve", C, "all = bytes + RU_RESERVE_BYTES;", "all = bytes < sizeof(RU_SELECT) ? (RU_U32)sizeof(RU_SELECT) : bytes;"),
    ("the reserve not zeroed", C, "for (i = 0; i < all; i++) {", "for (i = 0; i < bytes; i++) {"),
    ("the URB not zeroed", C, "raw[i] = 0;", ";"),
    ("no size limit", C, "if (bytes > RU_URB_LENGTH_MAX) {", "if (0) {"),
    ("the size limit a signed word", H, "0xFFFF    /* UrbHeader", "0x7FFF    /* UrbHeader"),
    ("one pipe too few", H, "(RU_U32)(pipes) * (RU_U32)sizeof(RU_PIPE))", "((RU_U32)(pipes) ? (RU_U32)(pipes) - 1 : 0) * (RU_U32)sizeof(RU_PIPE))"),
    ("no pool not seen", C, "if (raw == NULL) {", "if (0) {"),
    ("the function wrong", H, "RU_URB_SELECT_CONFIGURATION       0x0000", "RU_URB_SELECT_CONFIGURATION       0x0001"),
    ("no configuration in the URB", C, "urb->ConfigurationDescriptor = ConfigurationDescriptor;", ";"),
    ("the interface number left out", C, "info->InterfaceNumber = d[RU_IF_NUMBER];", ";"),
    ("the alternate left out", C, "info->AlternateSetting = d[RU_IF_ALTERNATE];", ";"),
    ("the number of pipes one too many", C, "info->NumberOfPipes = d[RU_IF_ENDPOINTS];", "info->NumberOfPipes = d[RU_IF_ENDPOINTS] + 1;"),
    ("MaximumTransferSize 0", C, "MaximumTransferSize = RU_DEFAULT_MAXIMUM_TRANSFER_SIZE;", "MaximumTransferSize = 0;"),
    ("the last pipe left out", C, "for (k = 0; k < info->NumberOfPipes; k++) {", "for (k = 0; k + 1 < info->NumberOfPipes; k++) {"),
    ("Interface left unset", C, "InterfaceList[i].Interface = info;", ";"),
    ("the interfaces on one another", C, "info = (RU_IFACE *)((RU_U8 *)info + info->Length);", ";"),
    ("no list not refused", C, "if (ConfigurationDescriptor == NULL || InterfaceList == NULL) {", "if (ConfigurationDescriptor == NULL) {"),
    ("no configuration not refused in Ex", C, "if (ConfigurationDescriptor == NULL || InterfaceList == NULL) {", "if (InterfaceList == NULL) {"),
    ("alternates other than 0 included", C, "(cfg, *from, -1, 0, -1,", "(cfg, *from, -1, -1, -1,"),
    ("a number more than once", C, "if (!(seen[d[RU_IF_NUMBER] >> 3] & bit)) {", "if (1) {"),
    ("two numbers of four taken for one", C, "1 << (d[RU_IF_NUMBER] & 7)", "1 << (d[RU_IF_NUMBER] & 3)"),
    ("the work list one short", C, "RdcuUsbdAlloc((n + 1) * (RU_U32)sizeof(RU_LIST))", "RdcuUsbdAlloc(n * (RU_U32)sizeof(RU_LIST))"),
    ("the work list leaked", C, "    RdcuUsbdFree(list);\n", ""),
    ("no work list not seen", C, "if (list == NULL) {", "if (0) {"),
    ("the size not given", C, "*Siz = urb->Length;", ";"),
    ("the size not 0 on a failure", C, "        *Siz = 0;\n", "        ;\n"),
    ("the size's place not checked", C, "if (Siz != NULL) {", "if (1) {"),
    ("the two versions swapped", C, "USBDI_Version = RU_USBDI_VERSION;\n        VersionInformation->Supported_USB_Version = RU_USB_VERSION;", "USBDI_Version = RU_USB_VERSION;\n        VersionInformation->Supported_USB_Version = RU_USBDI_VERSION;"),
    ("the version's place not checked", C, "if (VersionInformation != NULL) {", "if (1) {"),
    ("bulk given a figure", C, "} else if (EndpointType == RU_PIPE_INTERRUPT) {", "} else if (EndpointType == RU_PIPE_INTERRUPT || EndpointType == RU_PIPE_BULK) {"),
    ("control given a figure", C, "} else if (EndpointType == RU_PIPE_INTERRUPT) {", "} else if (EndpointType == RU_PIPE_INTERRUPT || EndpointType == RU_PIPE_CONTROL) {"),
    ("the isochronous overhead", C, "MaxPacketSize + 9", "MaxPacketSize + 13"),
    ("the interrupt overhead", C, "MaxPacketSize + 13", "MaxPacketSize + 9"),
    ("no stuffing", C, "bits * 8 * 7 / 6", "bits * 8"),
    ("low speed as full", C, "LowSpeed ? bits * 8 : bits", "bits"),
    # Windows 7's four (record 0024, section 3.4), held to the shared vectors.
    ("the bus time supported", C, "    return RU_STATUS_NOT_SUPPORTED;\n}", "    return RU_STATUS_SUCCESS;\n}"),
    ("the first sum's wrap not seen", C, "if (bytes < KeyNameStringLength) {", "if (0) {"),
    ("the second sum's wrap not seen", C, "if (bytes + DataLength < bytes) {", "if (0) {"),
    ("no paged buffer an error", C, "    if (info == NULL) {\n        return RU_STATUS_SUCCESS;", "    if (info == NULL) {\n        return RU_USBD_INSUFFICIENT_RESOURCES;"),
    ("the fixed part 0x14", H, "RU_FULL_INFO_BYTES        0x18", "RU_FULL_INFO_BYTES        0x14"),
    ("a warning not copied", C, "if ((RU_S32)status >= 0) {\n        from", "if (status == RU_STATUS_SUCCESS) {\n        from"),
    ("an error copied", C, "if ((RU_S32)status >= 0) {\n        from", "if (1) {\n        from"),
    ("DataOffset's high bytes left out", C, "((RU_U32)info[RU_FULL_INFO_DATA_OFFSET + 1] << 8) |", "0 |"),
    ("the copy one short", C, "for (i = 0; i < DataLength; i++) {", "for (i = 0; i + 1 < DataLength; i++) {"),
    ("the copy from the buffer's start", C, "((RU_U8 *)Data)[i] = info[from + i];", "((RU_U8 *)Data)[i] = info[i];"),
    ("the paged buffer leaked", C, "    RdcuUsbdFree(info);\n", ""),
    ("the open's failure not answered", C, "    if ((RU_S32)status < 0) {\n        return status;\n    }\n    status = USBD_GetRegistryKeyValue", "    if (0) {\n        return status;\n    }\n    status = USBD_GetRegistryKeyValue"),
    ("the key not closed", C, "    RdcuUsbdCloseKey(key);\n", ""),
    ("the names' lengths swapped", C, "status = USBD_GetRegistryKeyValue(key, KeyName, KeyNameLength, Parameter,\n                                      ParameterLength);", "status = USBD_GetRegistryKeyValue(key, KeyName, ParameterLength, Parameter,\n                                      KeyNameLength);"),
    ("no Offset not refused", C, "if (cfg == NULL || Offset == NULL) {", "if (cfg == NULL) {"),
    ("a short buffer walked", C, "if (BufferLength < RU_CONFIGURATION_BYTES) {", "if (BufferLength < 2) {"),
    ("a short buffer answered with Offset", C, "    if (BufferLength < RU_CONFIGURATION_BYTES) {\n        return", "    if (BufferLength < RU_CONFIGURATION_BYTES) {\n        *Offset = cfg;\n        return"),
    ("a short configuration taken", C, "if (cfg[0] < RU_CONFIGURATION_BYTES) {", "if (cfg[0] < 2) {"),
    ("the type not held", C, "if (cfg[1] != RU_TYPE_CONFIGURATION) {", "if (0) {"),
    ("wTotalLength past the buffer taken", C, "if (total > BufferLength ||", "if (0 ||"),
    ("wTotalLength under the interfaces taken", C, "total < ((RU_U32)cfg[4] + 1) * RU_CONFIGURATION_BYTES) {", "total < RU_CONFIGURATION_BYTES) {"),
    ("level 1 walked", C, "if (Level <= 1 || cfg[4] == 0) {", "if (Level == 0 || cfg[4] == 0) {"),
    ("no interface walked", C, "if (Level <= 1 || cfg[4] == 0) {", "if (Level <= 1) {"),
    ("the first pool's failure not seen", C, "    if (s == NULL) {\n", "    if (0) {\n"),
    ("the second pool's failure answered at NULL", C, "        RdcuUsbdFree(s);\n        *Offset = cfg;", "        RdcuUsbdFree(s);\n        *Offset = NULL;"),
    ("Offset left on success", C, "*Offset = (RU_S32)status < 0 ? at : NULL;", "*Offset = at;"),
    ("two bytes left not refused", C, "if ((RU_UPTR)(end - p) < 2) {", "if (0) {"),
    ("a length past the end taken", C, "if ((RU_UPTR)len > (RU_UPTR)(end - p)) {", "if (0) {"),
    ("a long interface refused at level 2", C, "(len != RU_INTERFACE_BYTES && level >= 3)) {", "(len != RU_INTERFACE_BYTES)) {"),
    ("a long interface taken at level 3", C, "(len != RU_INTERFACE_BYTES && level >= 3)) {", "0) {"),
    ("a first alternate other than 0 taken", C, "            if (first) {\n                if (alternate != 0) {", "            if (first) {\n                if (0) {"),
    ("an alternate seen twice taken", C, "if (s->AlternateSeen[alternate] == 1 ||", "if (0 ||"),
    ("alternates out of order refused at level 2", C, "(s->Alternate >= alternate && level >= 3)) {", "(s->Alternate >= alternate)) {"),
    ("a number seen twice taken", C, "if (numberSeen[number] == 1 ||", "if (0 ||"),
    ("numbers out of order taken at level 3", C, "(s->Number > number && level >= 3)) {", "0) {"),
    ("the number's place named at the alternate", C, "                        *at = p + RU_IF_NUMBER;", "                        *at = p + RU_IF_ALTERNATE;"),
    ("a new number's alternate not held", C, "                    if (alternate != 0) {\n                        *at = p + RU_IF_ALTERNATE;", "                    if (0) {\n                        *at = p + RU_IF_ALTERNATE;"),
    ("the endpoint count not held", C, "if (s->EndpointsSeen != s->EndpointsWanted && level >= 3) {", "if (0) {"),
    ("the endpoint count held at level 2", C, "if (s->EndpointsSeen != s->EndpointsWanted && level >= 3) {", "if (s->EndpointsSeen != s->EndpointsWanted) {"),
    ("the addresses kept across settings", C, "ruZero(s->EndpointSeen, sizeof(s->EndpointSeen));", ";"),
    ("the alternates kept across numbers", C, "ruZero(s->AlternateSeen, sizeof(s->AlternateSeen));", ";"),
    ("a short endpoint taken", C, "if (len < 7 || (len != 7 && level >= 3)) {", "if (len < 2 || (len != 7 && level >= 3)) {"),
    ("an endpoint before an interface taken", C, "            if (first) {\n                return RU_USBD_BAD_ENDPOINT_DESCRIPTOR;", "            if (0) {\n                return RU_USBD_BAD_ENDPOINT_DESCRIPTOR;"),
    ("an address twice taken", C, "if (s->EndpointSeen[p[2]] != 0) {", "if (0) {"),
    ("an association of 9 bytes taken", C, "if (len != 8 ||", "if (len < 8 ||"),
    ("an association past 255 taken", C, "(RU_U32)p[2] + (RU_U32)p[3] > 0x100 ||", "0 ||"),
    ("an association of no interface taken", C, "p[3] > cfg[4] || p[3] == 0) {", "p[3] > cfg[4]) {"),
    ("a bLength of 0 stepped over", C, "        if (len == 0) {\n            break;\n        }\n", "        if (len == 0) {\n            len = 1;\n        }\n"),
    ("the count of interfaces not held", C, "if ((RU_U16)interfaces != (RU_U16)cfg[4]) {", "if (0) {"),
]

BUILD = [
    ("an export left out", "rdcu_usbd.def", "    USBD_GetInterfaceLength=USBD_GetInterfaceLength@8\n", ""),
    ("one of Windows 7's four left out", "rdcu_usbd.def", "    USBD_ValidateConfigurationDescriptor=USBD_ValidateConfigurationDescriptor@20\n", ""),
    ("one of Windows 7's four on another routine", "rdcu_usbd.def", "USBD_QueryBusTime=USBD_QueryBusTime@8", "USBD_QueryBusTime=USBD_GetUSBDIVersion@4"),
    ("a decorated name left out", "rdcu_usbd.def", "    _USBD_ParseDescriptors@16=USBD_ParseDescriptors@16\n", ""),
    ("a decorated name misspelled", "rdcu_usbd.def", "_USBD_ParseConfigurationDescriptorEx@28=", "_USBD_ParseConfigurationDescriptorEX@28="),
    ("@28 written @24", "rdcu_usbd.def", "_USBD_ParseConfigurationDescriptorEx@28=", "_USBD_ParseConfigurationDescriptorEx@24="),
    ("a name on another routine", "rdcu_usbd.def", "USBD_ParseConfigurationDescriptor=USBD_ParseConfigurationDescriptor@12", "USBD_ParseConfigurationDescriptor=USBD_CalculateUsbBandwidth@12"),
    ("a name more", "rdcu_usbd.def", "EXPORTS\n", "EXPORTS\n    USBD_RegisterHcFilter=USBD_GetInterfaceLength@8\n"),
    ("the module's name", "rdcu_usbd.def", "NAME USBD.SYS", "NAME RDCUUSBD.SYS"),
    ("an argument too many", "rdcu_usbd.c,rdcu_usbd.h", "USBD_GetUSBDIVersion(RU_VERSION *VersionInformation)", "USBD_GetUSBDIVersion(RU_VERSION *VersionInformation, RU_U32 More)"),
    ("a major version of 1", "rdcu_usbd.rc", "#define RDCU_USBD_VER_CSV 0,", "#define RDCU_USBD_VER_CSV 1,"),
    ("another company", "rdcu_usbd.rc", "\"Retro Driver Consortium\\0\"\n            VALUE \"FileDescription\"", "\"Consortium\\0\"\n            VALUE \"FileDescription\""),
    ("a field of a structure left out", "rdcu_usbd.h", "    RU_U32 PipeFlags;\n", ""),
    ("a field of a structure moved", "rdcu_usbd.h", "    RU_U8  EndpointAddress;\n    RU_U8  Interval;\n", "    RU_U8  Interval;\n    RU_U8  EndpointAddress;\n"),
    ("a constant of the kits", "rdcu_usbd.h", "RU_DEFAULT_MAXIMUM_TRANSFER_SIZE  4096 ", "RU_DEFAULT_MAXIMUM_TRANSFER_SIZE  8192 "),
    ("writable data", "rdcu_usbd.c", "#include \"rdcu_usbd.h\"\n", "#include \"rdcu_usbd.h\"\nRU_U32 ruCount = 5;\nRU_U32 RU_API ruBump(void) { return ++ruCount; }\n#pragma comment(linker, \"/include:_ruBump@0\")\n"),
]


def read(path):
    with open(path, encoding="ascii", newline="") as f:
        return f.read().replace("\r\n", "\n")


def write(path, text):
    with open(path, "w", encoding="ascii", newline="\r\n") as f:
        f.write(text)


def copy(src, dst):
    if os.path.isdir(dst):
        shutil.rmtree(dst)
    shutil.copytree(src, dst)


def change(folder, files, old, new):
    for name in files.split(","):
        path = os.path.join(folder, name)
        text = read(path)
        if text.count(old) != 1:
            sys.exit("not found once in %s (%d): %s" % (name, text.count(old), old))
        write(path, text.replace(old, new))


def suite(scratch, msvc):
    # (compiled, passed)
    env = dict(os.environ)
    env["PATH"] = msvc + r"\VC98\Bin;" + msvc + r"\Common\MSDev98\Bin;" + env["PATH"]
    env["INCLUDE"] = msvc + r"\VC98\Include"
    env["LIB"] = msvc + r"\VC98\Lib"
    test = os.path.join(scratch, "test")
    exe = os.path.join(test, "m.exe")
    if os.path.exists(exe):
        os.remove(exe)
    r = subprocess.run(["cl", "/nologo", "/W3", "/Za", "/DXHCI_HOST_TEST", "/DRDCU_USBD_WITH_CORE",
                        "/Fem.exe", "test_usbd.c", r"..\usbd\rdcu_usbd.c", r"..\include\xhci_pipe.c"],
                       cwd=test, env=env, capture_output=True, text=True, shell=True)
    if r.returncode != 0 or not os.path.exists(exe):
        print(r.stdout[-600:])
        return False, False
    try:
        r = subprocess.run([exe], cwd=test, capture_output=True, text=True, timeout=60)
    except subprocess.TimeoutExpired:
        return True, False
    return True, r.returncode == 0 and " 0 failures" in r.stdout


def build(scratch):
    r = subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                        r"scripts\build-usbd.ps1", "-Src", os.path.join(scratch, "usbd"),
                        "-Out", os.path.join(scratch, "out")], capture_output=True, text=True)
    why = [x for x in r.stdout.splitlines() if x.startswith("ERROR") or "error" in x]
    return r.returncode == 0, why


def main():
    if len(sys.argv) < 2:
        sys.exit("a scratch folder is wanted")
    scratch = os.path.abspath(sys.argv[1])
    core = sys.argv[sys.argv.index("--core") + 1] if "--core" in sys.argv else os.path.join("..", "rdc-usb-core")
    msvc = os.environ.get("RDCU_MSVC6") or os.path.abspath(r"tools\MSVC600")
    os.makedirs(scratch, exist_ok=True)
    for d in ("test", "include"):
        os.makedirs(os.path.join(scratch, d), exist_ok=True)
    for n in ("test_usbd.c", "test_harness.h", "rdcu_nodialog.h", "usbd_w7_vectors.h"):
        shutil.copy(os.path.join("tests", "host", n), os.path.join(scratch, "test"))
    for d in (os.path.join(core, "candidate", "xhci98"), os.path.join(core, "src", "include"), os.path.join(core, "src", "xhci")):
        if os.path.isdir(d):
            for n in os.listdir(d):
                if n == "xhci_pipe.c" or n.endswith(".h"):
                    shutil.copy(os.path.join(d, n), os.path.join(scratch, "include"))
    src = os.path.join("src", "wdm", "usbd")
    work = os.path.join(scratch, "usbd")

    copy(src, work)
    if suite(scratch, msvc) != (True, True):
        sys.exit("the suite does not pass unchanged")
    ok, why = build(scratch)
    if not ok:
        sys.exit("the build does not pass unchanged: %s" % why)
    bad = 0
    for name, files, old, new in SUITE:
        copy(src, work)
        change(work, files, old, new)
        compiled, passed = suite(scratch, msvc)
        verdict = "killed" if compiled and not passed else "SURVIVED" if compiled else "DOES NOT COMPILE"
        bad += verdict != "killed"
        print("%-10s suite  %s" % (verdict, name), flush=True)
    for name, files, old, new in BUILD:
        copy(src, work)
        change(work, files, old, new)
        ok, why = build(scratch)
        bad += ok
        print("%-10s build  %s: %s" % ("SURVIVED" if ok else "killed", name, "" if ok else why[0] if why else "?"), flush=True)
    print("%d mutants, %d not killed" % (len(SUITE) + len(BUILD), bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
