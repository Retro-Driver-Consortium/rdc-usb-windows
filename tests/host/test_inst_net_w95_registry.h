/* Registry fixtures for the native adapter's protocol instances. */
typedef struct FX_PROTOCOL {
    const char *binding;
    const char *driver;
    int present;
    int classPresent;
} FX_PROTOCOL;

static FX_PROTOCOL protocols[] = {
    { "MSTCP\\0001", "NetTrans\\0007", 0, 0 },
    { "MSTCP\\0002", "NetTrans\\0008", 0, 0 },
    { "VREDIR\\0003", "NetClient\\0009", 0, 0 }
};
static HKEY enumRdcu = (HKEY)&enumRdcu;
static HKEY enumNetwork = (HKEY)&enumNetwork;
static HKEY enumMstcp = (HKEY)&enumMstcp;
static HKEY enumVredir = (HKEY)&enumVredir;
static HKEY enumRootDevices = (HKEY)&enumRootDevices;
static HKEY enumRootNet = (HKEY)&enumRootNet;
static HKEY rootNetNode = (HKEY)&rootNetNode;
static int rootNetPresent;
static LONG rootNetOpenError, rootNetDriverError;
static HKEY adapterBindings = (HKEY)&adapterBindings;
static HKEY otherBindings = (HKEY)&otherBindings;
static int protoFixture, failProtoClass, failProtoNode, failBindingQuery;
static int failProtocolDriver;

static int fx_protocol(const char *name)
{
    int i;

    for (i = 0; i < sizeof(protocols) / sizeof(protocols[0]); i++) {
        if (inst_eq(name, protocols[i].binding)) return i;
    }
    return -1;
}

static LONG fx_enum_binding(HKEY h, DWORD index, char *name, DWORD *size,
                            DWORD *reserved, DWORD *type, BYTE *data, DWORD *bytes)
{
    (void)reserved;
    (void)type;
    (void)data;
    (void)bytes;
    if (h == otherBindings) {
        if (failBindingQuery) return ERROR_ACCESS_DENIED;
        if (index > 0) return ERROR_NO_MORE_ITEMS;
        strcpy(name, "mstcp\\0002");
        *size = (DWORD)strlen(name);
        return ERROR_SUCCESS;
    }
    CHECK(h == adapterBindings, "enumerate the target adapter's Bindings");
    if (index >= sizeof(protocols) / sizeof(protocols[0])) return ERROR_NO_MORE_ITEMS;
    *size = (DWORD)strlen(protocols[index].binding);
    strcpy(name, protocols[index].binding);
    return ERROR_SUCCESS;
}

static LONG fx_delete_protocol_key(const char *path)
{
    int i;

    if (inst_starts(path, "Enum\\Network\\")) {
        i = fx_protocol(path + sizeof("Enum\\Network\\") - 1);
        if (i < 0 || !protocols[i].present) return ERROR_FILE_NOT_FOUND;
        if (i == 0 && failProtoNode) return ERROR_ACCESS_DENIED;
        protocols[i].present = 0;
        return ERROR_SUCCESS;
    }
    for (i = 0; i < sizeof(protocols) / sizeof(protocols[0]); i++) {
        char classPath[INST_DRIVER_PATH_CHARS];

        inst_driver_key_path(classPath, sizeof(classPath), 0, protocols[i].driver);
        if (inst_eq(path, classPath)) {
            if (i == 0 && failProtoClass) return ERROR_ACCESS_DENIED;
            if (!protocols[i].classPresent) return ERROR_FILE_NOT_FOUND;
            protocols[i].classPresent = 0;
            return ERROR_SUCCESS;
        }
    }
    return ERROR_PATH_NOT_FOUND;
}
