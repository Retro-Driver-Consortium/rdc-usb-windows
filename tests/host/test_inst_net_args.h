/* Run the engine's parser with the same version inputs used to choose a route. */
static void test_inst_net_args(void)
{
    static const struct {
        DWORD platform, major, minor;
        int hosted, hostedNt;
    } systems[] = {
        { VER_PLATFORM_WIN32_NT, 3, 10, 1, 1 },
        { VER_PLATFORM_WIN32_NT, 3, 51, 1, 1 },
        { VER_PLATFORM_WIN32_NT, 4, 0, 1, 1 },
        { VER_PLATFORM_WIN32_WINDOWS, 4, 0, 1, 0 },
        { VER_PLATFORM_WIN32_WINDOWS, 4, 10, 0, 0 },
        { VER_PLATFORM_WIN32_NT, 5, 0, 0, 0 }
    };
    char *remove[] = { "Setup", "/uninstall", "/force" };
    char *net[] = { "Setup", "/tbnet", "/thunderbolt" };
    char err[256];
    unsigned int i;

    for (i = 0; i < sizeof(systems) / sizeof(systems[0]); i++) {
        osv.dwPlatformId = systems[i].platform;
        osv.dwMajorVersion = systems[i].major;
        osv.dwMinorVersion = systems[i].minor;
        CHECK(inst_eng_parse(2, remove, err, sizeof(err)) == 0 &&
              opts.Uninstall && !opts.Force, "parse a plain uninstall");
        CHECK_EQ(inst_eng_parse(3, remove, err, sizeof(err)) == 0,
                 systems[i].hostedNt, "only hosted NT accepts /uninstall /force");
        if (systems[i].hostedNt) {
            CHECK(opts.Uninstall && opts.Force, "retain the NT uninstall override");
        }
        CHECK_EQ(inst_eng_parse(2, net, err, sizeof(err)) == 0,
                 systems[i].hosted, "only hosted routes accept /tbnet alone");
        if (systems[i].hosted) {
            CHECK(opts.TbNet && !opts.Thunderbolt,
                  "leave the installed-CM prerequisite in effect");
        }
        CHECK(inst_eng_parse(3, net, err, sizeof(err)) == 0 &&
              opts.TbNet && opts.Thunderbolt, "accept /tbnet /thunderbolt on all routes");
    }
}

static void test_tbnet_intel_cm(void)
{
    static const char *const files[] = {
        "98-me\\cm\\rdcucm.inf", "98-me\\cm\\rdcucm.sys",
        "98-me\\cm\\RDCUPFW.VXD", "98-me\\cm\\tbnet\\rdcunet.inf",
        "98-me\\cm\\tbnet\\rdcunet.sys"
    };
    static char cmInf[] = "[Version]\r\nDriverVer=01/01/2000," XHCI_VER_STR
                          "\r\n[Manufacturer]\r\nM=Models\r\n[Models]\r\n";
    char *args[] = { "Setup", "/cmonly", "/tbnet", "/yes" };
    char path[INST_PATH_CHARS], err[256];
    FX_FILE *f;
    unsigned int i;

    package_fixture("98-me", 0, INST_ARCH_X86, NULL);
    osv.dwPlatformId = VER_PLATFORM_WIN32_WINDOWS;
    osv.dwMajorVersion = 4;
    osv.dwMinorVersion = 10;
    osv.dwBuildNumber = 2222;
    for (i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
        join(path, sizeof(path), pkgDir, files[i]);
        f = fx_add(path, oldHash);
        if (inst_eq(strrchr(files[i], '.'), ".inf")) {
            f->bytes = cmInf;
            f->size = (DWORD)strlen(cmInf);
        }
    }
    CHECK(inst_eng_parse(4, args, err, sizeof(err)) == 0 &&
          opts.CmOnly && opts.TbNet && opts.Yes && !opts.Thunderbolt,
          "parse the ordinary CM-only networking request");
    carriesTb = 1;
    CHECK(check_package() && haveCm && haveNet, "read complete CM and networking media");
    carriesTb = 0;
    envNow.CmNhi = 1;
    tbIntel = inst_tb_intel("nhi");
    strcpy(tbIntelName, "Intel Thunderbolt");
    usbInclude = 0;

    opts.TbNet = 0;
    tb_question();
    CHECK(tbIntel && !tbInclude && !netInclude, "CM-only /yes keeps Intel by default");
    opts.TbNet = 1;
    tb_question();
    CHECK(tbInclude && netInclude && infText[INST_INF_CM] && infText[INST_INF_NET],
          "/tbnet selects the package CM and networking with Intel in use");

    memset(infKeep, 0, sizeof(infKeep));
    tbIntel = tbNhiPresent = 0;
    reset(0);
}
