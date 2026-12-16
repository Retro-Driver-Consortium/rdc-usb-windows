/* The hosted NT install and uninstall entry points use the applet fixture. */
static void native_net_card(const char *service)
{
    static const char cards[] = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\NetworkCards";
    HKEY list, card;

    CHECK(rec_save() && key_make(HKEY_LOCAL_MACHINE, cards, &list) &&
          key_make(list, "1", &card), "create the Network applet card");
    CHECK_EQ(fx_set(card, "ServiceName", 0, REG_SZ, (const BYTE *)service,
                    (DWORD)strlen(service) + 1), ERROR_SUCCESS, "set the card service");
}

static void native_net_refuses_uninstall(void)
{
    static const char cm[] = NTI_HOST_KEY "\\Drivers\\rdcucm";
    static const char *const name[] = { "rdcunet.sys", "rdcun31.sys" };
    static const char *const service[] = { "rdcunet7", "RdcuNet311" };
    int i;

    for (i = 0; i < 2; i++) {
        char file[NTI_PATH], hash[65], footer[32];
        HKEY key;
        FX_FILE *receipt;
        int before;

        reset();
        run.Uninstall = run.Yes = 1;
        native_net_card(service[i]);
        CHECK(key_make(HKEY_LOCAL_MACHINE, cm, &key), "seed an installed CM");
        CHECK(join(file, sizeof(file), plan.Drv, name[i]), "name the installed image");
        inst_sha256((const unsigned char *)"network", 7, hash);
        fx_add(file, hash)->size = 7;
        CHECK(rec_add(NTI_REC_FILE, file, 7, hash) &&
              rec_add(NTI_REC_KEY, cm, 0, NULL) &&
              inst_nt_rec_footer(footer, sizeof(footer), 2),
              "record the network image and CM registration");
        strcat(recText, footer);
        receipt = fx_add("C:\\INSTALL\\" NTI_REC_NAME, "record");
        receipt->bytes = recText;
        receipt->size = strlen(recText);
        before = writes;

        CHECK_EQ(run_uninstall(&run), INST_EXIT_REFUSED, "refuse uninstall with a configured adapter");
        CHECK(strstr(output, "Network applet's Adapters list") != NULL &&
              writes == before && !run.Changed && key_there(cm) == NTI_PRESENT &&
              file_state(file) == NTI_PRESENT, "explain removal in Network and keep both dependencies");

        unreadableKey = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\NetworkCards";
        CHECK_EQ(run_uninstall(&run), INST_EXIT_REFUSED, "refuse when the applet list is unreadable");
        CHECK(strstr(output, "could not check the Network applet's adapter list") != NULL &&
              writes == before, "report the unreadable list before any removal");
        unreadableKey = NULL;
        run.Force = 1;
        CHECK_EQ(run_uninstall(&run), INST_EXIT_DONE, "/force permits the recorded uninstall");
        CHECK(file_state(file) == NTI_ABSENT && key_there(cm) == NTI_ABSENT &&
              network_adapter_configured() == NTI_PRESENT,
              "/force removes the dependencies and leaves the applet entry");
    }
    {
        NTW_REMOVE removal;

        reset();
        run.Uninstall = run.Yes = 1;
        memset(&removal, 0, sizeof(removal));
        CHECK_EQ(uninstall_read(&run, &removal), -1, "prepare an uninstall before the card is added");
        native_net_card(service[0]);
        CHECK_EQ(uninstall_apply(&run, &removal), INST_EXIT_REFUSED,
                 "recheck the cards after preview before starting removal");
        free(removal.Entries);
    }
}

static void native_net_selects_nt_cm(void)
{
    NTW_PREPARED *prepared = NULL;
    NTW_CHOICES_STATE choices;
    HKEY key;

    reset();
    window_package();
    run.Kind = WWDM_SYS_NT4;
    run.Major = 4;
    run.Yes = run.TbNet = run.NoThunderbolt = 1;
    fx_pkg("rdcunet.sys", "network image");
    fx_pkg("oemsetup.inf", "network INF");
    CHECK_EQ(inst_ntw_prepare(&run, fr, &prepared, &choices), INST_EXIT_REFUSED,
             "/tbnet alone still requires an installed CM");
    inst_ntw_discard(prepared);
    prepared = NULL;
    CHECK(rec_save() && key_make(HKEY_LOCAL_MACHINE, NTI_HOST_KEY "\\Drivers\\rdcucm", &key),
          "seed a CM from an earlier install");
    CHECK_EQ(inst_ntw_prepare(&run, fr, &prepared, &choices), -1,
             "prepare /tbnet without /thunderbolt on an installed CM");
    CHECK(choices.On[NTW_C_TB] && choices.On[NTW_C_NET],
          "the hosted plan includes both the package CM and native networking");
    inst_ntw_discard(prepared);
}
