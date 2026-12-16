static void native_net_shared_class_key(int optOut, int outsideNetwork)
{
    const char *originalDriver = protocols[1].driver;

    reset();
    protoFixture = cmPresent = netBranch = 1;
    netNodes[3].present = netNodes[3].classPresent = 1;
    protocols[0].present = protocols[0].classPresent = 1;
    protocols[1].present = !outsideNetwork;
    rootNetPresent = outsideNetwork;
    protocols[1].driver = "nettrans\\0007";
    protocols[2].present = 0;
    options.Yes = 1;
    if (optOut) {
        base_package();
        CHECK(package_read(0), "read the base package for /notbnet");
        usbdHow = W95_USBD_KEEP;
        options.NoTbNet = 1;
        CHECK_EQ(inst_w95_plan_out(), -1, "plan opt-out with a shared class key");
        CHECK_EQ(inst_w95_ask(), -1, "confirm opt-out with a shared class key");
    }

    if (!outsideNetwork || !optOut) {
        failProtocolDriver = !outsideNetwork;
        rootNetDriverError = ERROR_ACCESS_DENIED;
        CHECK_EQ(optOut ? inst_w95_run() : inst_w95_uninstall(),
                 INST_EXIT_FAILED, "report an unreadable Driver on another Enum instance");
        CHECK(netNodes[3].present && protocols[0].present && protocols[0].classPresent,
              "keep the protocol and class key until the reference check can finish");
        failProtocolDriver = 0;
        rootNetDriverError = ERROR_SUCCESS;
    }

    /* /notbnet reads Root while saving the mode, before protocol cleanup. */
    if (!optOut && outsideNetwork) {
        rootNetOpenError = ERROR_FILE_NOT_FOUND;
        CHECK_EQ(inst_w95_uninstall(), INST_EXIT_FAILED,
                 "report an Enum instance that could not be opened");
        CHECK(netNodes[3].present && protocols[0].present && protocols[0].classPresent,
              "keep the class key when an enumerated instance cannot be opened");
        rootNetOpenError = ERROR_SUCCESS;
    } else if (!optOut) {
        rootNetPresent = 1;
        rootNetDriverError = ERROR_ACCESS_DENIED;
        CHECK_EQ(inst_w95_uninstall(), INST_EXIT_FAILED,
                 "report an unreadable Driver after finding a shared reference");
        CHECK(netNodes[3].present && protocols[0].present && protocols[0].classPresent,
              "keep the protocol and class key after a partial reference check");
        rootNetPresent = 0;
        rootNetDriverError = ERROR_SUCCESS;
    }

    CHECK_EQ(optOut ? inst_w95_run() : inst_w95_uninstall(), INST_EXIT_RESTART,
             "remove the native adapter with a shared protocol class key");
    CHECK(!netNodes[3].present && !protocols[0].present,
          "remove the adapter and its exclusive Enum protocol instance");
    CHECK((outsideNetwork ? rootNetPresent : protocols[1].present) &&
          protocols[0].classPresent,
          "keep NetTrans when a different surviving instance points to it");
    protocols[1].driver = originalDriver;
}

static void native_net_opt_out_without_cm(void)
{
    reset();
    base_package();
    CHECK(package_read(0) && !cmThere && !net_cm_available(),
          "read base media with no CM and no connected controller");
    netBranch = mwExists = options.NoTbNet = options.Yes = 1;
    netNodes[3].present = netNodes[3].classPresent = 1;
    mwValue = 2;
    usbdHow = W95_USBD_KEEP;
    CHECK_EQ(inst_w95_plan_out(), -1, "plan /notbnet with no available CM");
    CHECK_EQ(inst_w95_ask(), -1, "confirm /notbnet with no available CM");

    failMwSet = 1;
    CHECK_EQ(inst_w95_run(), INST_EXIT_FAILED, "a failed mode write stops node removal");
    CHECK(mwValue == 2 && netNodes[3].present, "retain the node until the mode is off");
    failMwSet = 0;
    CHECK_EQ(inst_w95_run(), INST_EXIT_RESTART, "retry /notbnet with no available CM");
    CHECK(mwExists && mwValue == 0 && !netNodes[3].present && !netNodes[3].classPresent,
          "write machine-wide mode off and remove the surviving adapter");
}
