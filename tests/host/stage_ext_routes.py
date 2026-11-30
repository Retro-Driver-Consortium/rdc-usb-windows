from pathlib import Path
import hashlib
import importlib.util
import json
import subprocess
import re
import sys
from unittest.mock import call, patch

# Compile the route functions verbatim against host fixtures. Fail if a named
# definition disappears; no second copy of the glue is maintained in tests.
root, stage, class_dir = map(Path, sys.argv[1:])

# Use the published package's paths and INF bytes, including pinned offers.
release = root / "releases/0.1.1.0"
shipped_9x = stage / "shipped9x"
inf_paths = sorted(p.relative_to(release) for p in release.rglob("*.inf")
                   if "98-me" in p.relative_to(release).parts[:-1])
for rel in inf_paths:
    target = shipped_9x / rel
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes((release / rel).read_bytes())
(shipped_9x / "files.lst").write_bytes(
    "".join("\\".join(rel.parts) + "\r\n" for rel in inf_paths).encode("ascii"))


def function(text, route, name):
    pattern = r'^(?:static )?(?:int |void |size_t |unsigned long |const char \*|LONG |const W95_INF_NEW \*)' + name + r'\([^{};]*\)\s*\{.*?^\}'
    matches = re.findall(pattern, text, re.M | re.S)
    if len(matches) != 1:
        raise SystemExit('expected one definition: ' + route + ':' + name)
    return matches[0]


def steps_9x_after_helper(text):
    # Keep the real reset and early return without pulling in the manual
    # instructions and their device enumeration dependencies.
    steps = function(text, 'eng', 'steps_9x')
    start = steps.index("    int needs = 0;") + len("    int needs = 0;")
    end = steps.index("    stepsCapture = 1;")
    return ("static int steps_9x_after_helper(void)\n{" + steps[start:end] +
            "    return -1;\n}")


def nt_boot_steps(text):
    # Exercise the boot-related part of the plan and the full image step
    # with fixture state, without running unrelated Win32 setup steps.
    plan = function(text, 'ntw', 'plan_make')
    install = function(text, 'ntw', 'run_install')
    plan = plan[plan.index('    p->Boot = boot_read('):]
    images = install[install.index('        case NTI_ST_IMAGES:'):
                     install.index('        case NTI_ST_USBD:')]
    return [
        'static int boot_plan_step(const NTW_RUN *r, NTW_PLAN *p)\n{\n' + plan,
        '''static int boot_install_images(NTW_RUN *r, NTW_PLAN *p)
{
    char path[MAX_PATH + 1];
    char sha[65];
    unsigned long n = 0;
    int i;
    int failed = 0;

    switch (NTI_ST_IMAGES) {
''' + images + '''    }
    return !failed;
}''',
    ]


for route, names in {
    'eng': ['group_of_inf', 'group_binary', 'auto_restage_bound', 'manual_store_upgrade', 'auto_restage_needed', 'restage_requested',
            'auto_restage_target', 'restage_trap_ready', 'restage_trap_plan',
            'auto_restage_store_route', 'auto_restage_group_covered',
            'restage_uas_catalog', 'restage_movable', 'trap_scan', 'store_matches',
            'ehci_image_compare', 'queued_image_nt', 'auto_restage_ehci', 'ehci_restage_plan',
            'ehci_inf_path', 'ehci_run_nt', 'ehci_run_9x', 'inst_eng_stk_ehci_line',
            'identical_oem', 'stage_nt', 'group_in_run', 'stale_group_nt', 'stale_hlpr_nt', 'stale_plan',
            'flat_listed', 'reg_text3',
            'fn_apply_info', 'fn_apply_driver_date', 'fn_apply_inf_stamp', 'fn_apply_older_inf',
            'fn_apply_stamp_diff', 'fn_apply_inf_nt',
            'fn_apply_inf_list', 'fn_apply_old_inf_9x',
            'fn_apply_inf_9x', 'fn_apply_visit_9x', 'fn_apply_bound_9x',
            'fn_apply_storage_owned', 'fn_apply_storage_record', 'fn_apply_storage_clear',
            'fn_apply_queue_9x',
            'fn_release_store', 'fn_apply_binding_nt', 'fn_apply_path_nt', 'fn_apply_bound_nt', 'fn_apply_result',
            'fn_advise_image_nt', 'fn_apply_image_nt', 'fn_apply_image_9x', 'fn_apply_image',
            'fn_apply_flat_file', 'fn_apply_monitor_9x', 'fn_apply_storage_9x',
            'fn_apply_storage_restart', 'fn_apply_storage_pending', 'fn_apply_storage_finish',
            'fn_apply_pending_nt', 'fn_apply_pending_9x',
            'other_inf_named', 'other_staged_data', 'other_pending_resolve', 'other_find', 'ext_copy_file', 'other_owned_copy', 'other_replace_sources', 'other_copy_file', 'other_9x_keeps',
            'other_installed_pkg', 'other_store_remove', 'other_unstage', 'other_retire_inf',
            'other_stage_record', 'other_stage_nt', 'other_block', 'inst_eng_other_pkg_tick', 'other_run_set', 'other_remove_copies', 'other_ext_off',
            'other_selection', 'other_ext_withdraw', 'other_run', 'fn_scope', 'fn_journal_path',
            'fn_journal_error', 'fn_journal_state', 'fn_recover_row', 'fn_prune_key',
            'fn_path_in_dir', 'fn_path_owned', 'fn_decode', 'fn_encode',
            'fn_uas_withdraw_retry', 'vsd_delete_line', 'vsd_entry_r', 'sys_9x_paths', 'sys_9x_entry', 'sys_9x_conflict',
            'sys_9x_uas_wait', 'sys_9x_uas_preflight', 'sys_9x_take_back', 'sys_9x_withdraw',
            'fn_prepare_dir', 'fn_record', 'fn_begin_image', 'fn_begin_io', 'cls_put', 'fn_copy_io', 'fn_retire_begin',
            'fn_audio_oem', 'fn_audio_refresh', 'fn_retire_copy', 'fn_audio_keeps',
            'fn_retire_versions', 'fn_realtek_keeps', 'uas_image_match',
            'plan_version_9x', 'pdr_install', 'stor_front_install',
            'fn_unstage_row', 'fn_unstage_versions', 'fn_prune_row', 'cls_staged_get', 'fn_keep_legacy_storage',
            'fn_remove_legacy', 'pending_path', 'fn_uas_pending_delete',
            'fn_uas_remove_service', 'fn_uas_remove_installed', 'fn_uas_remove_ready',
            'infs_9x', 'placed9x_forget', 'file_remove_9x', 'uas_units_9x',
            'uas_node_9x', 'uas_remove_nodes_9x', 'fn_uas_remove_9x_locked', 'fn_uas_remove_9x',
            'fn_withdraw_storage', 'fn_remove_io', 'fn_remove_needed', 'fn_storage_bridge_current', 'fn_storage_current',
            'fn_uas_service_reusable', 'fn_uas_stage_current', 'fn_uas_current', 'fn_uas_plan_reuse', 'trust_add', 'fn_gamepad_media_hash', 'fn_audio_current', 'fn_gamepad_result', 'fn_gamepad_9x', 'fn_gamepad_pending', 'fn_gamepad_receipt', 'fn_gamepad_install',
            'tag_file', 'fn_media_inf', 'fn_gamepad_store', 'fn_trust_unread', 'fn_catalog_signer', 'fn_trust_compare', 'fn_release_trust_left', 'fn_gamepad_stage_path',
            'fn_gamepad_nt', 'fn_install_row', 'fn_trust_state', 'fn_remove_row', 'fn_remove_release', 'fn_remove_plan', 'fn_remove_owned_uas', 'warn_uninstall',
            'stor_kept', 'stor_will_install', 'stor_note', 'stor_print_plan',
            'fn_remove_all', 'own_names', 'job_file_for', 'own_remove_in', 'own_remove',
            'fn_planned', 'fn_storage_withdraw', 'fn_available', 'inst_eng_cls_line',
            'inst_eng_fn_label', 'inst_eng_fn_state', 'fn_9x_offer', 'fn_uac1_withdraw', 'inst_eng_fn_line', 'inst_eng_fn_all',
            'inst_eng_fn_group', 'inst_eng_fn_all_state', 'inst_eng_fn_can_all', 'inst_eng_fn_can_choose', 'cls_print_plan', 'inst_eng_stor_note',
            'inst_eng_stor_state', 'inst_eng_stor_short', 'inst_eng_stor_summary_final',
            'fn_audio_carried', 'fn_read_files', 'fn_mfr_index', 'fn_carried', 'fn_initial', 'fn_uas_withdraw',
            'inf_only_name', 'inf_only_leaf', 'inf_only_live_path', 'inf_only_original',
            'inf_only_prior', 'inf_only_recorded', 'inf_only_owned', 'inf_only_nt_path',
            'inf_only_stage_record', 'inf_only_stage', 'inf_only_newer', 'inf_only_nt_target', 'inf_only_nt_ready', 'inf_only_install_nt', 'inf_only_refresh_nt', 'inf_only_9x_path',
            'inf_only_pending_name', 'inf_only_pending_values', 'inf_only_sweep_9x', 'inf_only_clear_9x',
            'inf_only_refresh_9x', 'fn_notify_io',
            'fn_pair', 'fn_folder', 'fn_stage_uas', 'fn_image', 'cls_image', 'offer_9x_selected', 'flat_inf_in_plan', 'package_files', 'offer_devicepath_one', 'offer_devicepath', 'devicepath_compose', 'fn_9x_offer_fits', 'offer_devicepath_steps',
            'offer_parent', 'flat_journal_file', 'flat_delete', 'offer_prune',
            'flat_remove_list', 'flat_drop_work', 'flat_move_in',
            'pkg_src', 'tag_one', 'package_tag', 'flat_media_inf', 'flat_inf_bytes', 'flat_inf_copy', 'copy_one', 'local_committed', 'flat_tag',
            'flat_check_one', 'flat_free_one', 'make_flat_copy',
            'cls_remove_in', 'fn_realtek_stage', 'fn_stage_io',
            'inst_eng_fn_count', 'inst_eng_uas_offered',
            'inst_eng_uas_state', 'uas_package', 'uas_inf_arch_ok', 'package_inf_arch_ok',
            'uas_inf_catalog', 'inst_eng_fn_basic_line', 'wininit_pending_line',
            'wininit_pending', 'cls_unit_copied', 'vid_leave_copy', 'replace_image_nt', 'stale_fix_nt', 'stale_files_nt',
            'fn_replan', 'stor_ignore_choices', 'fn_read', 'inst_eng_stor_summary', 'inst_eng_ext_line', 'group_verdicts', 'package_root', 'check_package',
            'inf_source', 'fn_previous', 'fn_read_image', 'fn_read_io',
            'fn_uas_previous_image', 'inst_eng_resident_plan', 'sys_9x', 'plan_still_holds',
            'fn_clear_intent', 'fn_finish', 'fn_complete_io', 'fn_restore_copy',
            'fn_front_begin', 'fn_front_end', 'fn_recover',
            'fn_remove_image', 'fn_recorded_or_unread',
            'inst_eng_other_pkg', 'inst_eng_other_summary',
            'cls_stage_one', 'cls_stage', 'vid_keep', 'vid_stage', 'wwdm_gate',
            'fn_trust_needed', 'fn_trust_add', 'fn_trust_remove', 'fn_remove_receipts', 'cls_install', 'fn_copy_inf', 'fn_media_unused', 'fn_retire_media', 'copies_remove', 'local_remove'],
    'wiz': ['comp_usb_state', 'comp_usb_click', 'comp_keep', 'comp_shown', 'comp_stor_text', 'othlist_id',
            'ext_box_enabled', 'ext_group_tick', 'ext_list_sync', 'othlist_fn_sync', 'othlist_fn_click', 'othlist_choice_rows',
            'summary_driver_choices', 'summary_fn_choices', 'rows_stack', 'st_comp_row'],
    'ntw': ['absent_err', 'join', 'plan_free', 'pkg_path', 'write_id', 'read_back', 'write_driver',
            'external_plan', 'external_install', 'un_read', 'set_recorded',
            'audio_file_ok', 'audio_owned', 'audio_keys_absent', 'audio_file_name',
            'audio_source_state', 'audio_plan', 'plan_make', 'plan_say', 'boot_replace',
            'run_uninstall'],
    'w95w': ['join', 'audio_read', 'package_read', 'audio_ask', 'sum_path', 'sums_prune', 'inf_new',
             'put_file_checked', 'put_inf_expected', 'remove_older_infs',
             'audio_owned_path', 'audio_record', 'audio_install',
             'external_available', 'external_pick', 'external_unbound',
             'external_install', 'remove_copies', 'audio_recorded',
             'audio_remove', 'w95_skip_xhci_inf', 'package_sums',
             'inst_w95_uninstall', 'wu_file_mark', 'wu_files',
             'wu_stop', 'w95_env', 'set_check', 'inst_w95_read',
             'pfw_plan', 'no_work', 'inst_w95_ask', 'put_inf_new', 'record_failed',
             'inst_w95_run'],
}.items():
    source = 'rdcuwiz.c' if route == 'wiz' else 'rdcu_inst_' + route + '.c'
    text = (root / 'src/installer' / source).read_text(encoding='ascii')
    chunks = []
    if route == 'eng':
        chunks.append(re.search(r'^#define INST_PATH_CHARS[ \t]+[0-9]+', text, re.M).group())
        for name in ['FN_REALTEK_DIR', 'FN_REALTEK_OLD', 'CLS_UNITS', 'INST_PLACED9X_KEY',
                     'INST_GROUPS', 'INST_GROUP_S98', 'INST_GROUP_NET',
                     'INST_VE_UAS_DELETE', 'INST_VE_UAS_DELETE_CONFLICT', 'INST_VE_UNREAD',
                     'INST_VE_UAS_OTHER_DELETE', 'FN_RECORD_CHARS', 'FN_TRUST_CERT_SHA256',
                     'FN_TRUST_UAS_CAT_SHA256', 'FN_TRUST_PAD_CAT_SHA256',
                     'FN_TRUST_MIDI_CAT_SHA256', 'FN_TRUST_AUDIO_CAT_SHA256']:
            chunks.append(re.search(r'^#define ' + name + r'[^\n]*', text, re.M).group())
        chunks.append(re.search(r'^static const struct \{[^}]+\} fnTrustRows\[\].*?^\};',
                                text, re.M | re.S).group())
        chunks.append(re.search(r'^static const char \*const pdrMarkExt\[.*?^\};',
                                text, re.M | re.S).group())
        chunks.append(re.search(r'^static const char fnStorageWithdraw\[\].*?;',
                                text, re.M | re.S).group())
        chunks.append(re.search(r'^static const char \*const instInfFile\[.*?^\};',
                                text, re.M | re.S).group())
        chunks.append(re.search(r'^static const char \*const groupService\[.*?^\};',
                                text, re.M | re.S).group())
        chunks.append(re.search(r'^static const char \*const instInfService\[.*?^\};',
                                text, re.M | re.S).group())
        chunks.append(re.search(r'^static int autoRestage\[.*?;', text, re.M).group())
        chunks.append(re.search(r'^static int fnStorageDeferred;', text, re.M).group())
        chunks.append(re.search(r'^static const char \*const ownRetired\[.*?;',
                                text, re.M).group())
        chunks.append(re.search(r'^typedef struct _INF_ONLY_ORIGINAL .*?^\} INF_ONLY_ORIGINAL;'
                                r'\n\ntypedef BOOL .*?PFN_INF_ONLY_ORIGINAL.*?;$',
                                text, re.M | re.S).group())
        chunks.append(re.search(r'^enum \{\n    INF_REFRESH_PRUNE,.*?^\};',
                                text, re.M | re.S).group())
        for name in ['OTHFILE', 'OTHREAD', 'OTHPKG', 'OTHSET', 'OTHREC', 'FNCTX', 'WIPEND', 'UN9X', 'VSD_DELETE', 'FN_IMAGE', 'FN_BIND_9X', 'FN_SIGNER']:
            chunks.append(re.search(r'^typedef struct _' + name +
                                    r' \{.*?^\} ' + name + r';',
                                    text, re.M | re.S).group())
        chunks.append(re.search(r'^static const FN_IMAGE fnImages\[\].*?^\};',
                                text, re.M | re.S).group())
    if route == 'ntw':
        for name in ['NTW_VER', 'NTW_DEF', 'NTW_PLAN', 'NTW_UN']:
            chunks.append(re.search(r'^typedef struct _' + name + r' \{.*?^\} ' + name + r';', text, re.M | re.S).group())
        defs = re.search(r'^static const NTW_DEF ntwDefs\[\].*?^#define NTW_AUDIO_FIRST[^\n]+', text, re.M | re.S).group()
        chunks.insert(2, defs)
        chunks.append('#define NTW_UN_SPARE 8\nstatic NTW_UN *unHeld;')
    if route == 'w95w':
        chunks.append(re.search(r'^#define W95_PAGE[^\n]+', text, re.M).group())
        chunks.append(re.search(r'^static int pfwPresent;.*?^static int nInfNew;',
                                text, re.M | re.S).group())
    # Types precede fixture declarations; bodies follow them.
    (stage / ('ext_' + route + '_types.h')).write_bytes(('\r\n'.join(chunks) + '\r\n').encode('ascii'))
    chunks = []
    for name in names:
        body = function(text, route, name)
        if route == 'eng' and name in ('fn_record', 'fn_begin_io', 'fn_begin_image', 'fn_copy_io',
                                        'fn_complete_io', 'fn_remove_image'):
            body = body.replace(name + '(', name + '_tx(', 1)
        chunks.append(body)
    if route == 'eng':
        journal = (root / 'src/installer/rdcu_inst_fnj.h').read_text(encoding='ascii')
        chunks.insert(0, function(journal, 'fnj', 'fn_journal_missing_key'))
        chunks.insert(1, function(journal, 'fnj', 'fn_journal_read'))
        chunks.insert(2, re.search(r'^#define CLS_STAGED_KEY[^\n]*', text, re.M).group())
    if route == 'eng':
        plan = function(text, 'eng', 'plan')
        start = plan.index('        if (((trapOem[d->Inf]')
        end = plan.index('        /* A device this run already reached', start)
        chunks.append('static void restage_plan_runs(DEVREC *d)\n{\n' +
                      plan[start:end] + '}')
        # Use the result expression at the normal end of the NT install.
        install = function(text, route, 'run_install_nt').split('\nstopped:', 1)[0]
        finish = install.rsplit('    return ', 1)[1]
        chunks.append('static int nt_install_result(void)\n{\n    return ' + finish + '}')
    if route == 'ntw':
        chunks.extend(nt_boot_steps(text))
    if route == 'eng':
        chunks.append(steps_9x_after_helper(text))
    (stage / ('ext_' + route + '_body.h')).write_bytes(('\r\n\r\n'.join(chunks) + '\r\n').replace('\r\r\n','\r\n').encode('ascii'))

eng = (root / 'src/installer/rdcu_inst_eng.c').read_text(encoding='ascii')
chunks = [function(eng, 'eng', name) for name in
          ('inf_unused', 'remove_own_infs', 'finish_remove', 'stop_uninstall', 'run_uninstall_nt')]
(stage / 'ext_eng_uninstall_body.h').write_bytes(
    ('\n\n'.join(chunks) + '\n').replace('\n', '\r\n').encode('ascii'))

# The Tree uninstall uses the real engine routes with fake Win32 operations.
tree_routes = {
    'rdcu_inst_eng.c': ['legacy_tree_version', 'tray_old_exe_remove',
                        'tray_keys_remove', 'dir_remove'],
    'rdcu_inst_jrnw.c': ['inst_jrnw_delete_9x'],
    'rdcu_inst_trkeyw.c': ['w_leaf_state', 'w_have_key', 'w_delete_key'],
}
chunks = []
for source, names in tree_routes.items():
    body = (root / 'src/installer' / source).read_text(encoding='ascii')
    chunks.extend(function(body, source, name) for name in names)
(stage / 'trkey_uninstall_body.h').write_bytes(
    ('\n\n'.join(chunks) + '\n').replace('\n', '\r\n').encode('ascii'))

wiz = (root / 'src/installer/rdcuwiz.c').read_text(encoding='ascii')
# Give the host variant the shipping template without its installer manifest.
rc = (root / 'src/installer/rdcuwiz.rc').read_text(encoding='ascii')
components = re.search(r'^IDD_COMPONENTS DIALOG.*?^END$', rc, re.M | re.S).group()
(stage / 'wizcomponents_dialog.rc').write_bytes(
    (components + '\n').replace('\n', '\r\n').encode('ascii'))
layout = ['page_redraw', 'text_h', 'comp_stor_text', 'comp_stor_h',
          'comp_du', 'comp_shown', 'comp_text_h', 'boot_row_height', 'rows_stack',
          'boot_keep', 'boot_clear', 'comp_stack', 'comp_layout', 'st_comp_dirline_ok',
          'st_comp_longest', 'st_comp_words', 'st_comp_vis_ok', 'st_comp_row',
          'st_comp_variant']
chunks = [re.search(r'^static const int compRows\[.*?^\};', wiz, re.M | re.S).group()]
chunks.extend(function(wiz, 'wiz', name) for name in layout)
chunks.append(re.search(r'^static RECT st_rect\([^{};]*\)\s*\{.*?^\}', wiz, re.M | re.S).group())
(stage / 'wizcomponents_body.h').write_bytes(
    ('\n\n'.join(chunks) + '\n').replace('\n', '\r\n').encode('ascii'))

(stage / 'ext_summary_body.h').write_bytes(
    (function(wiz, 'wiz', 'summary_fn_choices') + '\n').replace('\n', '\r\n').encode('ascii'))

# Feed the C parser the emitter's output for every INF in the shipped table.
# The contents that accompany STAGE.TXT are irrelevant to this parser test.
spec = importlib.util.spec_from_file_location("external_stage", root / "scripts/check-external-stage.py")
external = importlib.util.module_from_spec(spec)
spec.loader.exec_module(external)

class ControlFixture:
    def read(self, path):
        return b"fixture\r\n"

_, rows = external.read_table(root / "src/wdm/external-stage.tsv")
control = external.control_files(ControlFixture(), rows)
(stage / "ext_control_lines.h").write_bytes(
    "".join("    " + json.dumps(line) + ",\r\n"
            for line in control["STAGE.TXT"].decode("ascii").splitlines()).encode("ascii"))

# Cross-check the emitted labels against their wording record.
draft_path = root / "scripts/arrival-installer/drafts.json"
drafts = json.loads(draft_path.read_text(encoding="ascii"))["drafts"]
draft_prefix = "scripts/check-external-stage.py PACKAGES "
package_drafts = [draft for draft in drafts if draft["set"] == "30" and
                  (" PACKAGES " in draft["where"] or "PACKAGE metadata" in draft["where"])]
expected = {}
for draft in package_drafts:
    if not draft["where"].startswith(draft_prefix):
        raise SystemExit("External PACKAGE draft lacks its source: " + draft["where"])
    ident = draft["where"][len(draft_prefix):]
    if ident in expected:
        raise SystemExit("Duplicate External PACKAGE draft: " + ident)
    expected[ident] = draft["text"]
emitted = dict((ident, desc)
               for _, ident, _, desc in (line.split("|") for line in
                   control["STAGE.TXT"].decode("ascii").splitlines()
                   if line.startswith("PACKAGE|")))
if emitted != expected:
    raise SystemExit("External PACKAGE descriptions differ from their drafts")

# Use the recorded vendor digests with the emitter's CONTROL.TXT formatting
# and its digest of the real STAGE.TXT.
pin_text = (root / "src/wdm/external.commit").read_text(encoding="ascii")
rows = re.findall(r"^# SHA256 ([0-9a-f]{64})  (SHA256\.TXT|NOTICE\.md)$",
                  pin_text, re.M)
digests = {name: digest for digest, name in rows}
if len(rows) != 2 or set(digests) != {"SHA256.TXT", "NOTICE.md"}:
    raise SystemExit("external.commit must record the pinned SHA256.TXT and NOTICE.md digests")
control_bytes = control["CONTROL.TXT"]
fixture_hash = hashlib.sha256(ControlFixture().read("")).hexdigest()
for name, digest in digests.items():
    old = (fixture_hash + "  " + name).encode("ascii")
    if control_bytes.count(old) != 1:
        raise SystemExit("CONTROL.TXT must contain one digest for " + name)
    control_bytes = control_bytes.replace(old, (digest + "  " + name).encode("ascii"))
pin = re.search(r'^#define INST_EXT_SUMS[ \t]+"([0-9a-f]{64})"$',
                (root / "src/installer/rdcu_inst_core.h").read_text(encoding="ascii"),
                re.M)
if not pin or hashlib.sha256(control_bytes).hexdigest() != pin[1]:
    raise SystemExit("CONTROL.TXT from external.commit and external-stage.tsv differs from INST_EXT_SUMS")

coverage = (root / "docs/testing/older-external-drivers.md").read_text(encoding="ascii")
coverage = coverage.split("## Host route coverage", 1)[1]
for phrase in ("test_ext_eng", "rdcu_inst_eng.c", "update withdrawal",
               "owned copy replacement", "legacy storage retention"):
    if phrase not in coverage:
        raise SystemExit("Host route record omits " + phrase)
# Exercise the engine's early return before OS dispatch using the parsed
# switches and a simulated version reading.
engine = (root / 'src/installer/rdcu_inst_eng.c').read_text()
engine = engine[engine.index('\nint inst_eng_begin(int argc, char **argv)\n'):]
gate = re.search(r'^(#ifdef RDCU_SCOPE_98UP\n    if \(opts\.Audio.*?\n#endif\n)'
                 r'(?=    if \(osv\.dwPlatformId == VER_PLATFORM_WIN32_WINDOWS\) \{)',
                 engine, re.M | re.S).group(1)
(stage / 'ext_audio_engine.h').write_bytes(gate.replace('\n', '\r\n').encode('ascii'))

def read_pinned_uas(git, pin):
    uas_paths = ("src/class/uas/rdcuas.inf", "src/basic/uas/rdcuas.inf")
    pinned_paths = subprocess.check_output(
        git + ["ls-tree", "-r", "--name-only", pin, "--", *uas_paths],
        text=True, encoding="ascii").splitlines()
    uas_inf = next((path for path in uas_paths if path in pinned_paths), None)
    if uas_inf is None:
        raise SystemExit(f"Function-driver pin {pin} has no rdcuas.inf")
    return subprocess.check_output(git + ["show", f"{pin}:{uas_inf}"])


def check_legacy_uas_layout():
    legacy = "src/basic/uas/rdcuas.inf"
    git = ["git", "-C", "fixture"]
    blob = b"[Version]\r\n"
    with patch.object(subprocess, "check_output", side_effect=[legacy + "\n", blob]) as run:
        result = read_pinned_uas(git, "fixture-pin")
    expected = [
        call(git + ["ls-tree", "-r", "--name-only", "fixture-pin", "--",
                    "src/class/uas/rdcuas.inf", legacy], text=True, encoding="ascii"),
        call(git + ["show", f"fixture-pin:{legacy}"]),
    ]
    if result != blob or run.call_args_list != expected:
        raise SystemExit("Pinned UAS fixture failed to read the legacy INF")


check_legacy_uas_layout()


def check_audio_trust(source, manifest):
    audio = re.findall(r'^\| `audio/nt-x64/(rdcuaud\.inf|rdcuaud\.cat)` \| '
                       r'[0-9]+ \| `([a-f0-9]{64})` \|$', manifest, re.M)
    pin = re.findall(r'^#define FN_TRUST_AUDIO_CAT_SHA256 "([a-f0-9]{64})"$', source, re.M)
    row = re.findall(r'\{\s*"rdcuaud", "([^"]+)", "([^"]+)", FN_TRUST_AUDIO_CAT_SHA256, -1 \}',
                     source)
    return (len(audio) == 2 and row == [('rdcuaud.inf', 'rdcuaud.cat')] and
            'rdcuaud.inf' in dict(audio) and pin == [dict(audio).get('rdcuaud.cat')])



# The class checkout is optional for host-only builds. When supplied, read
# the pinned blob rather than the checkout's current INF or a substitute.
pinned_uas = stage / "pinned_uas_inf.h"
if class_dir.is_dir():
    pin = next(line for line in (root / "src/wdm/class.commit").read_text().splitlines()
               if line and not line.startswith("#"))
    git = ["git", "-C", str(class_dir)]
    manifest = subprocess.check_output(git + ["show", f"{pin}:releases/MANIFEST.md"],
                                       text=True, encoding="ascii")
    trust_source = (root / "src/installer/rdcu_inst_eng.c").read_text(encoding="ascii")
    if not check_audio_trust(trust_source, manifest):
        raise SystemExit("Audio trust row and digest must match the pinned FD release manifest")
    audio_inf = subprocess.check_output(git + ["show", f"{pin}:releases/audio/nt-x64/rdcuaud.inf"],
                                        text=True, encoding="ascii")
    if not re.search(r"^CatalogFile\.NTamd64\s*=\s*rdcuaud\.cat$", audio_inf, re.M | re.I):
        raise SystemExit("The pinned FD audio INF must name the audio trust catalog")
    cert = subprocess.check_output(git + ["show", f"{pin}:releases/rdc-usb-function-drivers.cer"])
    cert_rows = ["    " + ", ".join(str(byte) for byte in cert[i:i + 20]) + ","
                 for i in range(0, len(cert), 20)]
    (stage / "pinned_fd_cert.h").write_bytes(
        ("#define HAVE_PINNED_FD_CERT 1\r\nstatic const unsigned char pinnedFdCert[] = {\r\n"
         + "\r\n".join(cert_rows) + "\r\n};\r\n").encode("ascii"))
    blob = read_pinned_uas(git, pin)
    blob.decode("ascii")
    rows = ["    " + ", ".join(str(byte) for byte in blob[i:i + 20]) + ","
            for i in range(0, len(blob), 20)]
    pinned_uas.write_bytes(("#define HAVE_PINNED_UAS 1\r\nstatic char pinnedUas[] = {\r\n"
                            + "\r\n".join(rows) + "\r\n    0\r\n};\r\n")
                           .encode("ascii"))
else:
    print("SKIP pinned audio trust check: no function-driver checkout.")
    (stage / "pinned_fd_cert.h").write_bytes(b"#define HAVE_PINNED_FD_CERT 0\r\n")
    pinned_uas.write_bytes(
        b"#define HAVE_PINNED_UAS 0\r\n"
        b'#define PINNED_UAS_SKIP "SKIP pinned UAS INF: no function-driver checkout '
        b'(use -ClassDir or RDCU_FUNCTION_DIR)."\r\n')

# The release may preserve a signed UAS set that differs from the source
# template. Read the exact pin for the restage route fixture.
uas_release = stage / "pinned_uas_release.h"
release_data = "#define HAVE_PINNED_UAS_RELEASE 0\n"
if class_dir.is_dir():
    git = ["git", "-C", str(class_dir)]
    release_dir = "releases/uas/nt-x64"
    files = subprocess.check_output(
        git + ["ls-tree", "-r", "--name-only", pin, "--", release_dir],
        text=True, encoding="ascii").splitlines()
    if files:
        signed_inf, signed_sys, signed_cat = [
            subprocess.check_output(git + ["show", f"{pin}:{release_dir}/rdcuas.{ext}"])
            for ext in ("inf", "sys", "cat")
        ]
        signed_inf.decode("ascii")
        rows = ["    " + ", ".join(str(byte) for byte in signed_inf[i:i + 20]) + ","
                for i in range(0, len(signed_inf), 20)]
        release_data = ("#define HAVE_PINNED_UAS_RELEASE 1\n"
                        "static char pinnedUasRelease[] = {\n" + "\n".join(rows) +
                        "\n    0\n};\n")
        for name, data in (("Sys", signed_sys), ("Cat", signed_cat)):
            release_data += (f'static const char pinnedUas{name}[] = '
                             f'"{hashlib.sha256(data).hexdigest()}";\n')
uas_release.write_bytes(release_data.replace("\n", "\r\n").encode("ascii"))
# The release-1 ownership fallback is checked against the released blobs.
names = ("rdcuflpn.inf", "rdcucdc.inf", "rdcucdcm.inf", "rdcurnds.inf")
prior_rows = []
if class_dir.is_dir():
    git = ["git", "-C", str(class_dir)]
    prior_pin = "770293e61ba837fea05b05f3a2577e65889e92a3"
    old_paths = subprocess.check_output(
        git + ["ls-tree", "-r", "--name-only", prior_pin, "--", "releases"],
        text=True, encoding="ascii").splitlines()
    for name in names:
        for family in ("nt-x86", "nt-x64"):
            if family == "nt-x64" and name == "rdcucdcm.inf":
                continue
            path, = (p for p in old_paths if p.endswith(f"/{family}/{name}"))
            blob = subprocess.check_output(git + ["show", prior_pin + ":" + path])
            lines = blob.decode("ascii").splitlines(keepends=True)
            text = "\n".join("        " + json.dumps(line) for line in lines)
            prior_rows.append("    { " + json.dumps(name) + ",\n" + text + " },")
(stage / "prior_refresh_infs.h").write_bytes(
    ("\n".join(prior_rows) + "\n").replace("\n", "\r\n").encode("ascii"))
