static void native_net_removes_protocols(int optOut)
{
    static const char image[] = "C:\\WIN\\SYSTEM\\rdcun95.sys";
    char hash[65];
    int i;

    reset();
    options.Yes = 1;
    protoFixture = netBranch = cmPresent = 1;
    netNodes[3].present = netNodes[3].classPresent = 1;
    for (i = 0; i < sizeof(protocols) / sizeof(protocols[0]); i++) {
        protocols[i].present = protocols[i].classPresent = 1;
    }
    inst_sha256((const unsigned char *)"native", 6, hash);
    fx_add(image, hash);
    CHECK(inst_w95_rec_sum(&rec, netImage95, hash) && record_write(),
          "record the adapter image");
    if (optOut) {
        base_package();
        CHECK(package_read(0), "read the base package for /notbnet");
        usbdHow = W95_USBD_KEEP;
        options.NoTbNet = mwExists = 1;
        CHECK_EQ(inst_w95_plan_out(), -1, "plan an explicit opt-out with networking already off");
        CHECK_EQ(inst_w95_ask(), -1, "confirm the explicit opt-out");
    }
    failBindingQuery = 1;
    CHECK_EQ(optOut ? inst_w95_run() : inst_w95_uninstall(), INST_EXIT_FAILED,
             "report an unreadable binding on another device");
    CHECK(protocols[0].present && protocols[0].classPresent && netNodes[3].present &&
          netNodes[3].classPresent && file_state(image), "preserve keys when sharing cannot be checked");
    failBindingQuery = 0;
    failProtoClass = 1;
    CHECK_EQ(optOut ? inst_w95_run() : inst_w95_uninstall(), INST_EXIT_FAILED,
             "report a failed protocol class delete");
    CHECK(protocols[0].present && protocols[0].classPresent && netNodes[3].present &&
          netNodes[3].classPresent && file_state(image), "keep both links on failure for retry");

    failProtoClass = 0;
    failProtoNode = 1;
    CHECK_EQ(optOut ? inst_w95_run() : inst_w95_uninstall(), INST_EXIT_FAILED,
             "report failure deleting the protocol instance after deleting its class key");
    CHECK(protocols[0].present && !protocols[0].classPresent && netNodes[3].present,
          "keep the adapter's binding when the protocol instance could not be deleted");

    failProtoNode = 0;
    CHECK_EQ(optOut ? inst_w95_run() : inst_w95_uninstall(), INST_EXIT_RESTART,
             "retry removes the native adapter and restarts");
    CHECK(!netNodes[3].present && !netNodes[3].classPresent &&
          !protocols[0].present && !protocols[0].classPresent,
          "delete the adapter's bindings and both keys of the exclusive protocol");
    CHECK(protocols[1].present && protocols[1].classPresent,
          "preserve both keys of the protocol another adapter still binds");
    CHECK(protocols[2].present && protocols[2].classPresent,
          "preserve the NetClient binding target");
    CHECK_EQ(file_state(image), optOut, "/notbnet keeps the staged image");
}
