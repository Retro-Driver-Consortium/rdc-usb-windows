#ifndef RDCU_INST_FNSTAGE_H
#define RDCU_INST_FNSTAGE_H

static int fn_changes(void)
{
    int i;

    for (i = 0; fnReady && i < INST_FN_COUNT; i++) {
        if (fn_planned(i) && (fnChoice.Tick[i] || fnHad[i])) {
            return 1;
        }
    }
    return 0;
}

static unsigned flat_copy_mask_9x(unsigned mask)
{
    if (mask == 0 && usbInclude && fn_changes()) {
        return INST_STAGE_ALL;
    }
    return mask;
}

/* A deduplicated OEM copy can prove staging. Audio also needs ownership
 * when it retargets that copy's source media. */
static int fn_selection_oem(int row, const char *inf, const FNCTX *selection,
                            char *oem, size_t cap, int owned)
{
    char key[INST_PATH_CHARS], sub[64], data[INST_PATH_CHARS + 1100], hex[65];
    int r, own;

    fn_journal_path(row, key, sizeof(key));
    sprintf(sub, "Transactions\\%s\\Staged", selection->Token);
    join(key, sizeof(key), key, sub);
    r = other_stage_record(key, inf, data, sizeof(data), "read Staged", 0);
    if (r <= 0) {
        return r;
    }
    if (!other_staged_data(data, &own, hex, oem, cap)) {
        return -1;
    }
    return (!owned || own) && inst_eq(hex, selection->Hash) ?
           other_store_holds(oem, hex) : 0;
}

#endif
