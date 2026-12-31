from pathlib import Path
import hashlib
import json
import subprocess
import re
import sys
from unittest.mock import call, patch

# Compile the route functions verbatim against host fixtures. Fail if a named
# definition disappears; no second copy of the glue is maintained in tests.
root, stage, class_dir = map(Path, sys.argv[1:])


# Inspect registry rows in every section, including decorated sections.
def stage_class_mw_values():
    row = re.compile(
        r'^\s*("?)HKLM\1\s*,\s*("?)SYSTEM\\CurrentControlSet\\Services\\RdcUsb\2'
        r'\s*,\s*(?:"([^"]*)"|([^,;"]*?))\s*(?:[,;]|$)', re.I)
    fixture = root / "tests/host/fixtures/uas-machine-values.inf"
    paths = [(root, fixture)]
    paths.extend((root, p) for p in sorted((root / "src/wdm/class").glob("*.inf")))
    paths.extend((class_dir, p) for p in sorted((class_dir / "releases").rglob("*.inf")))
    rows = []
    for base, path in paths:
        data = path.read_bytes()
        encoding = "utf-16" if data.startswith((b"\xff\xfe", b"\xfe\xff")) else "utf-8-sig"
        for number, line in enumerate(data.decode(encoding, errors="surrogateescape").splitlines(), 1):
            match = row.match(line)
            if match:
                name = match[3] if match[3] is not None else match[4]
                source = f"{path.relative_to(base).as_posix()}:{number}"
                rows.append(f"    {{ {json.dumps(name)}, {json.dumps(source)} }},\n")
    (stage / "class_mw_values.h").write_text("".join(rows), encoding="ascii")


stage_class_mw_values()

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
    pattern = r'^(?:static )?(?:int |void |size_t |unsigned long |char \*|const char \*|LONG |const W95_INF_NEW \*|DWORD WINAPI )' + name + r'\([^{};]*\)\s*\{.*?^\}'
    matches = re.findall(pattern, text, re.M | re.S)
    if len(matches) != 1:
        raise SystemExit('expected one definition: ' + route + ':' + name)
    return matches[0]


def nt_boot_steps(text):
    # Exercise the boot-related part of the plan and the full image step
    # with fixture state, without running unrelated Win32 setup steps.
    plan = function(text, 'ntw', 'plan_make')
    install = function(text, 'ntw', 'run_install')
    plan = plan[plan.index('    p->Boot = boot_read('):]
    # The scopes that carry no boot piece take the other branch of an #if
    # around this part; the full scope's is what is exercised here.
    plan = plan.replace('#endif\n', '', 1)
    install_dir = install[install.index('        case NTI_ST_INSTALLDIR:'):
                          install.index('        case NTI_ST_IMAGES:')]
    images = install[install.index('        case NTI_ST_IMAGES:'):
                     install.index('        case NTI_ST_USBD:')]
    return [
        '''static int install_dir_step(NTW_RUN *r, NTW_PLAN *p)
{
    HKEY k;
    LONG e;

    switch (NTI_ST_INSTALLDIR) {
''' + install_dir + '''    }
    return INST_EXIT_DONE;
}''',
        'static int boot_plan_step(const NTW_RUN *r, NTW_PLAN *p)\n{\n' + plan,
        '''static int boot_install_images(NTW_RUN *r, NTW_PLAN *p)
{
    char path[MAX_PATH + 1];
    char sha[65];
    unsigned long n = 0;
    int i;
    int failed = 0;
    int held = 0;

    switch (NTI_ST_IMAGES) {
''' + images + '''    }
    return !failed;
}''',
    ]


PRNMON_NAMES = {'prnmon_hex', 'prnmon_receipt_9x', 'prnmon_read_9x', 'prnmon_plan_9x',
                'prnmon_prepare_9x', 'prnmon_remove_9x', 'prn_subkeys', 'prn_plan'}


def prnmon_feature(text):
    return '#define PRNMON_KEY' in text or 'static int prn_plan(void)' in text


def check_prnmon_inventory(core_text):
    # Every released 98-me rdcuprmn.dll and the pinned function-driver one
    # must be in the installer's trusted inventory (design record 0250).
    want = set()
    for sums in sorted((root / 'releases').glob('*/SHA256.TXT')):
        for line in sums.read_text(encoding='ascii', errors='replace').splitlines():
            parts = line.split()
            if len(parts) >= 2 and parts[1].lower() == 'usbdrv/printer/98-me/rdcuprmn.dll':
                want.add(parts[0].lower())
    pin = root / 'scripts/class-release-files.sha256'
    if pin.exists():
        for line in pin.read_text(encoding='ascii').splitlines():
            parts = line.split()
            if len(parts) >= 2 and parts[1].lower() == 'usbdrv/printer/98-me/rdcuprmn.dll':
                want.add(parts[0].lower())
    table = re.search(r'instPrnmonShipped\[\] = \{(.*?)\};', core_text, re.S)
    have = set(h.lower() for h in re.findall(r'"([0-9A-Fa-f]{64})"', table.group(1))) if table else set()
    missing = sorted(want - have)
    if not want or missing:
        raise SystemExit('instPrnmonShipped lacks a shipped 98-me rdcuprmn.dll: ' + ', '.join(missing))


for route, names in {
    'eng': ['group_of_inf', 'group_binary', 'auto_restage_bound', 'pending_image_nt', 'restage_image_pending', 'auto_restage_needed', 'restage_requested',
            'auto_restage_target', 'restage_trap_ready', 'restage_manual_advice', 'restage_trap_plan', 'restage_settle',
            'auto_restage_store_route', 'auto_restage_group_covered',
            'restage_uas_catalog', 'restage_movable', 'restage_record', 'trap_scan', 'restage_scan_plan', 'store_matches',
            'ehci_image_compare', 'queued_image_nt', 'auto_restage_ehci', 'ehci_restage_plan',
            'ehci_inf_path', 'ehci_run_nt', 'ehci_run_9x', 'inst_eng_stk_ehci_line',
            'identical_oem', 'copy_oem_retry', 'stage_nt', 'group_in_run', 'stale_group_nt', 'stale_hlpr_nt', 'stale_plan',
            'flat_join', 'have_disk_entry', 'have_disk_hash', 'serial_inf_shipped', 'serial_inf_older', 'serial_inf_name', 'flat_entry', 'flat_find', 'flat_listed3', 'flat_listed', 'flat_offer_listed', 'reg_text3', 'reg_dword3',
            'fn_apply_info', 'fn_apply_driver_date', 'fn_apply_inf_stamp', 'fn_apply_older_inf',
            'fn_apply_stamp_diff', 'fn_apply_inf_nt',
            'fn_apply_inf_list', 'fn_apply_old_inf_9x',
            'fn_apply_owned_inf_9x', 'fn_apply_refresh_owned_9x', 'fn_apply_refresh_mismatch_9x', 'fn_apply_inf_9x', 'fn_apply_visit_9x', 'fn_apply_bound_9x', 'fn_front_installed_9x', 'fn_front_inf_owned_9x',
            'fn_apply_storage_owned', 'fn_apply_storage_record', 'fn_apply_storage_clear',
            'fn_apply_queue_9x',
            'fn_serial_other_inf', 'fn_release_store', 'fn_apply_binding_nt', 'fn_apply_path_nt', 'fn_image_child', 'fn_image_inf', 'fn_apply_bound_nt', 'fn_apply_result',
            'fn_setup_error', 'fn_class_image_node', 'fn_install_image_nt', 'fn_image_restart', 'fn_discard_image_nt',
            'fn_stage_image_nt', 'fn_image_package_nt', 'fn_image_binding_nt',
            'fn_image_store_collision_nt', 'fn_rebind_image_nt', 'fn_preview_image_nt', 'fn_apply_image_nt',
            'inf_only_row_name_9x', 'fn_apply_image_9x', 'fn_apply_image',
            'flat_media_inf', 'flat_inf_bytes', 'flat_file_matches',
            'local_dir', 'prnmon_hex', 'prnmon_receipt_9x', 'prnmon_read_9x', 'prnmon_plan_9x',
            'prnmon_prepare_9x', 'prnmon_remove_9x',
            'serial_port_binding_9x', 'serial_image_file_9x', 'serial_port_shipped', 'serial_port_blocked_9x',
            'fn_apply_flat_file', 'fn_apply_monitor_9x', 'fn_apply_serial_port_9x', 'serial_port_file_9x', 'fn_apply_storage_9x',
            'fn_apply_storage_restart', 'fn_apply_storage_pending', 'fn_apply_storage_finish',
            'fn_apply_pending_nt', 'fn_apply_pending_9x',
            'other_inf_named', 'other_staged_data', 'other_pending_resolve',
            'fn_stage_9x', 'other_store_remove', 'other_unstage', 'other_retire_inf',
            'other_stage_record', 'other_time_later', 'other_time_past', 'other_stage_fresh_nt', 'other_stage_nt', 'other_remove_copies',
            'other_rec_load', 'other_rmdirs', 'other_remove', 'other_uninstall',
            'fn_scope', 'fn_journal_path', 'mw_value_remove', 'mw_values_remove',
            'fn_journal_error', 'fn_value', 'fn_journal_state', 'fn_recover_row', 'fn_prune_key',
            'fn_path_in_dir', 'fn_path_owned', 'fn_decode', 'fn_encode',
            'fn_uas_withdraw_retry', 'vsd_delete_line', 'vsd_entry_r', 'sys_9x_paths', 'sys_9x_entry', 'sys_9x_conflict',
            'sys_9x_uas_wait', 'sys_9x_uas_preflight', 'sys_9x_take_back', 'sys_9x_withdraw',
            'fn_prepare_dir', 'fn_record', 'fn_begin_image', 'fn_begin_io', 'cls_put', 'fn_copy_io', 'fn_retire_begin',
            'fn_audio_oem', 'fn_audio_refresh', 'fn_retire_copy', 'fn_audio_keeps',
            'fn_retire_versions', 'fn_realtek_keeps', 'uas_image_match',
            'plan_version_9x', 'uas_considered_9x', 'uas_ios_descendant', 'uas_ios_letters',
            'stale_usb_kept', 'stale_usb_save', 'stale_usb_absent', 'usb9x_clear_driver', 'stale_usb_clear',
            'stale_usb_visit', 'stale_usb_steps', 'stale_usb_9x', 'stale_usb_undo_needed', 'stale_usb_prune',
            'pdr_state_op', 'pdr_same_op', 'pdr_put_op', 'pdr_move_op', 'pdr_drop_op',
            'pdr_mark_op', 'pdr_flush_op', 'pdr_seal_op', 'pdr_sealed_op',
            'late_inf_read', 'late_inf_same', 'late_inf_put', 'controller_inf_put',
            'staged_inf_paths', 'recover_staged_inf_9x', 'recover_uas_inf_9x',
            's98_same_inf', 'selected_install',
            'uas_index_9x', 'stor_inf_paths', 'stor_inf_put', 'stor_inf_save', 'stor_infs_drop', 'stor_infs_forget', 'stor_inf_newer', 'recover_storage_infs_9x', 'refresh_storage_infs_9x', 'stage_uas_inf_9x', 'finish_uas_inf_9x', 'upg_end', 'atom_name',
            'uas_boot_logon_enabled', 'uas_boot_trigger', 'uas_boot_schedule',
            'pdr_install_row', 'pdr_install', 'stor_front_install',
            'fn_unstage_row', 'fn_unstage_versions', 'fn_prune_row', 'cls_staged_get', 'fn_keep_legacy_storage',
            'fn_remove_legacy', 'pending_path', 'fn_uas_system_image', 'fn_uas_pending_delete',
            'fn_uas_remove_service', 'fn_uas_remove_installed', 'fn_uas_remove_ready',
            'serial_inf_published', 'infs_9x', 'placed9x_forget', 'file_remove_9x', 'disk_units_9x',
            'uas_node_9x', 'uas_remove_nodes_9x', 'fn_uas_remove_9x_locked', 'fn_uas_remove_9x',
            'fn_withdraw_storage', 'fn_remove_io', 'fn_remove_needed', 'fn_storage_bridge_current', 'fn_storage_current',
            'fn_uas_service_reusable', 'fn_uas_stage_current', 'fn_uas_current', 'fn_uas_plan_reuse', 'trust_add', 'fn_gamepad_media_hash', 'fn_audio_current', 'fn_gamepad_result', 'fn_gamepad_9x', 'fn_gamepad_pending', 'fn_gamepad_receipt',
            'tag_file', 'fn_media_inf', 'fn_gamepad_store', 'fn_trust_unread', 'fn_catalog_signer', 'fn_trust_compare', 'fn_release_trust_left', 'fn_gamepad_stage_path',
            'fn_gamepad_nt', 'fn_serial_child_current', 'fn_install_row', 'fn_trust_state', 'fn_remove_row', 'fn_remove_release', 'fn_remove_plan', 'fn_remove_owned_uas', 'warn_uninstall',
            'stor_first_edition', 'package_file_rel', 'stor_nusb_detected', 'stor_outcome', 'stor_will_install',
            'stor_note', 'stor_pair_left', 'stor_print_plan',
            'fn_remove_all', 'own_names', 'job_file_for', 'own_remove_in', 'own_remove',
            'fn_planned', 'fn_storage_withdraw', 'fn_unread_text', 'fn_available', 'inst_eng_cls_line',
            'inst_eng_fn_label', 'inst_eng_fn_state', 'fn_9x_offer', 'fn_uac1_withdraw', 'inst_eng_fn_line', 'inst_eng_fn_all',
            'inst_eng_fn_group', 'inst_eng_fn_all_state', 'inst_eng_fn_can_all', 'inst_eng_fn_can_choose', 'cls_print_plan', 'inst_eng_stor_note',
            'inst_eng_stor_state', 'inst_eng_stor_short', 'stor_comp_append', 'inst_eng_stor_comp_note', 'inst_eng_stor_summary_final',
            'fn_audio_carried', 'fn_read_files', 'fn_mfr_index', 'fn_carried', 'fn_initial', 'fn_uas_withdraw',
            'inf_only_name', 'inf_only_nt_name', 'inf_only_leaf', 'inf_only_driver_key', 'inf_only_live_path', 'inf_only_original',
            'inf_only_prior', 'inf_only_recorded', 'inf_only_owned', 'inf_only_nt_bound_path', 'inf_only_nt_path',
            'inf_only_stage_record', 'inf_only_stage', 'inf_only_newer', 'inf_only_nt_eligible', 'inf_only_nt_target', 'inf_only_nt_ready', 'inf_only_manual_id',
            'inf_only_select_manual', 'inf_only_class_guid', 'inf_only_serial_value', 'inf_only_serial_receipt', 'inf_only_serial_sweep', 'fn_serial_ports_there', 'fn_serial_ports_remove', 'inf_only_serial_read',
            'inf_only_serial_comdb', 'inf_only_serial_release', 'inf_only_serial_finish', 'inf_only_serial_binding', 'inf_only_nt_move_ready', 'inf_only_install_nt', 'inf_only_newdev', 'inf_only_refresh_nt', 'inf_only_9x_path', 'binding_w95', 'serial_adapter_binding_9x',
            'inf_only_target_9x', 'inf_only_pending_name', 'inf_only_pending_values', 'inf_only_sweep_9x', 'inf_only_clear_9x',
            'inf_only_refresh_9x', 'fn_notify_io',
            'fn_pair', 'fn_folder', 'fn_stage_uas', 'fn_image', 'cls_image', 'offer_9x_selected', 'earlier_dir', 'left_removal_selected',
            'left_devicepath_project', 'flat_inf_in_plan', 'package_files', 'devicepath_slot', 'devicepath_steps_folder', 'offer_devicepath', 'devicepath_compose', 'fn_9x_offer_fits', 'offer_devicepath_steps', 'devicepath_write',
            'offer_parent', 'have_disk_parent', 'flat_journal_file', 'flat_delete', 'offer_prune',
            'flat_missing', 'local_committed', 'have_disk_delete', 'flat_remove_list', 'flat_drop_work', 'flat_move_in',
            'have_disk_offer', 'have_disk_rel', 'pkg_src', 'tag_one', 'package_tag', 'cut_bytes', 'cut_form', 'cut_drop_one', 'cut_serial', 'list_flush', 'flat_inf_copy', 'copy_one', 'flat_tag',
            'flat_check_one', 'flat_free_one', 'make_flat_copy', 'flat_select', 'copy_plan_9x',
            'flat_remove', 'have_disk_copy', 'have_disk_remove',
            'cls_remove_in', 'fn_realtek_stage', 'fn_stage_io',
            'inst_eng_fn_count', 'inst_eng_uas_offered',
            'inst_eng_uas_state', 'uas_package', 'uas_inf_arch_ok', 'package_inf_arch_ok',
            'uas_inf_catalog', 'inst_eng_fn_basic_line', 'wininit_pending_line',
            'wininit_pending', 'cls_unit_copied', 'vid_leave_copy',
            'pending_matches_nt', 'hlpr_path', 'hlpr_boot_config', 'hlpr_snapshot',
            'hlpr_keep_restart', 'hlpr_load_owed', 'hlpr_resume_restart', 'hlpr_observe', 'replace_image_nt', 'stale_fix_nt', 'stale_files_nt',
            'fn_replan', 'fn_read', 'inst_eng_stor_summary', 'group_verdicts', 'package_root', 'check_package',
            'net_nhi', 'net_in_force', 'net_nhi_count', 'net_decide', 'net_set',
            'tb_apply', 'tb_decide', 'tb_question',
            'inf_source', 'fn_previous', 'fn_read_image', 'fn_read_io',
            'fn_uas_previous_image', 'inst_eng_resident_plan', 'sys_9x', 'plan_still_holds',
            'fn_clear_intent', 'fn_finish', 'fn_complete_io', 'fn_restore_copy',
            'fn_front_by_windows', 'fn_front_begin', 'fn_front_end', 'fn_recover',
            'fn_remove_image', 'fn_recorded_or_unread',
            'cls_stage_one', 'cls_stage', 'vid_keep', 'vid_stage', 'ntw_window_take', 'wwdm_log_system', 'hosted_refusal', 'wwdm_gate', 'inst_eng_parse',
            'fn_trust_needed', 'fn_trust_add', 'fn_trust_remove', 'fn_remove_receipts', 'cls_install', 'fn_copy_inf', 'fn_media_unused', 'fn_retire_media', 'copies_remove', 'local_remove'],
    'wiz': ['comp_usb_state', 'comp_keep', 'comp_shown', 'othlist_id',
            'othlist_fn_sync', 'othlist_fn_click', 'othlist_choice_box', 'othlist_choice_rows',
            'choice_page_has_rows',
            'summary_driver_choices', 'summary_fn_choices', 'rows_stack', 'st_comp_row'],
    'ntw': ['reject', 'absent_err', 'key_start', 'end_code', 'join', 'reading', 'plan_free', 'pkg_path', 'write_id', 'read_back', 'audio_def_name', 'write_driver',
            'audio_connect', 'audio_other_marked', 'audio_entries_made', 'audio_disconnect', 'audio_key_path',
            'un_read', 'un_serial_ports', 'set_recorded',
            'audio_file_ok', 'audio_owned', 'audio_keys_absent', 'audio_file_name',
            'audio_source_state', 'audio_plan', 'net_current', 'host_start_reject', 'host_start_action', 'net_plan', 'set_entry', 'set_key_read', 'set_image_keep', 'sets_plan', 'sets_record', 'plan_make', 'plan_say', 'boot_replace', 'rec_drop', 'gb_file', 'gb_out', 'set_out',
            'set_delete_one', 'delete_retired_net_value', 'native_net_recorded', 'retire_net', 'net_stage_file', 'net_stage', 'net_commit', 'net_restore',
            'host_start_write', 'host_start_release', 'net_finish',
            'network_adapter_configured',
            'network_uninstall_allowed',
            'uninstall_read', 'uninstall_apply', 'ask_yes', 'ask_remove',
            'window_note', 'run_uninstall', 'ntw_run_body',
            'ntw_start', 'inst_ntw_run', 'inst_ntw_discard', 'inst_ntw_prepare',
            'inst_ntw_confirm', 'inst_ntw_apply'],
    'w95w': ['reject', 'join', 'rel95', 'src95', 'audio_read', 'package_read', 'audio_ask', 'sum_path', 'sums_prune', 'inf_new',
             'put_file_checked', 'put_inf_expected', 'remove_older_infs',
             'audio_owned_path', 'record_full', 'audio_record', 'audio_install',
             'absent', 'w95_reg_text', 'ctl_read', 'prn_key', 'prn_subkeys', 'prn_owned', 'serial_port_ready', 'prn_plan', 'prn_unregister',
             'record_read_at', 'record_read', 'record_take_up',
             'remove_copies', 'native_net_recorded', 'retired_net_recorded',
             'w95_read_back', 'net_value', 'net_machine_mode', 'net_write_mode',
             'net_binding', 'net_enum_bindings', 'net_driver_modes', 'net_removal_ready',
             'w95_set_delete', 'set_defaults_clear',
             'net_reference_used',
             'net_binding_used', 'net_remove_key', 'remove_net_protocol', 'remove_net_protocols',
             'remove_net_nodes', 'remove_retired_net', 'sum_recorded',
             'audio_remove', 'w95_skip_xhci_inf', 'package_sums',
             'hid_target', 'hid_folder', 'hid_same', 'hid_kept', 'hid_probe', 'hid_legacy_remove',
             'hid_remove_folder', 'hid_delete', 'hid_remove', 'hid_beside', 'hid_settle', 'hid_held', 'hid_hold',
             'hid_beside_free', 'hid_install',
             'uninstall_plan', 'inst_w95_uninstall',
             'w95_env', 'set_check', 'inst_w95_read',
             'net_pfw_refuse', 'net_pfw_required', 'pfw_mode95', 'pfw_run_mode95', 'pfw_decode_only95', 'no_work', 'cm_stage_only', 'class_file_owed', 'serial_owed', 'prn_left_alone', 'set_recorded', 'prn_monitor_left', 'sets_choose', 'sets_owed', 'hid_owed', 'nothing_to_do', 'pfw_plan',
             'net_cm_available', 'net_cm_required', 'net_plan95',
             'inst_w95_boxes', 'page_has_box', 'inst_w95_plan_out', 'inst_w95_choose', 'inst_w95_plan_choices', 'inst_w95_ask', 'put_inf_new', 'record_failed',
             'native_net_stage', 'native_net_commit', 'set_remove', 'set_clear_refused', 'inst_w95_run'],
}.items():
    source = 'rdcuwiz.c' if route == 'wiz' else 'rdcu_inst_' + route + '.c'
    text = (root / 'src/installer' / source).read_text(encoding='ascii')
    chunks = []
    if route == 'wiz':
        page_proc = re.search(r'^static WIZ_DLGRET CALLBACK page_proc\([^;{}]*\)'
                              r'\s*\{.*?^\}', text, re.M | re.S)
        if not page_proc or not re.search(
                r'case WM_COMMAND:.*?case IDC_S_ADVANCED:\s*'
                r'if \(!settings_leave\(dlg, page\)\) \{\s*return TRUE;\s*\}'
                r'\s*advPage = page;\s*DialogBoxParamA\(hInst, '
                r'MAKEINTRESOURCEA\(IDD_ADVANCED\)', page_proc.group(), re.S):
            raise SystemExit('page_proc must validate settings and open Advanced on its command')
    if route == 'eng':
        chunks.append(re.search(r'^#define INST_PATH_CHARS[ \t]+[0-9]+', text, re.M).group())
        for name in ['DP_COMPOSED', 'DP_ROOT_OFF', 'DP_OFFER_OFF', 'OFFER_FIND_UAC1', 'PK_COPY', 'FN_REALTEK_DIR', 'FN_REALTEK_MEDIA', 'FN_REALTEK_OLD', 'CLS_UNITS', 'INST_PLACED9X_KEY',
                     'INST_MAX_STALE', 'HLPR_RESTART_KEY', 'INST_GROUPS', 'INST_GROUP_S98', 'INST_GROUP_NET',
                     'INST_VE_UAS_DELETE', 'INST_VE_UAS_DELETE_CONFLICT', 'INST_VE_UNREAD',
                     'INST_VE_UAS_OTHER_DELETE', 'INST_UAS_LOGON_CHECK', 'INST_UAS_LOGON_VALUE',
                     'FN_RECORD_CHARS', 'INST_ERROR_NO_DRIVER_SELECTED', 'INF_NT_NO_COMPAT', 'FN_TRUST_CERT_SHA256',
                     'FN_TRUST_UAS_CAT_SHA256', 'FN_TRUST_PAD_CAT_SHA256',
                     'FN_TRUST_MIDI_CAT_SHA256', 'FN_TRUST_AUDIO_CAT_SHA256', 'FN_TRUST_SERIAL_CAT_SHA256',
                     'PRNMON_KEY', 'PRNMON_DLL', 'FN_SERIAL_PORT_SHA256', 'FN_SERIAL_PORT_PREVIOUS_SHA256', 'FN_SERIAL_PORT_0200_SHA256', 'FN_SERIAL_PORT_0210_SHA256', 'FN_SERIAL_PORT_0220_SHA256',
                     'FN_SERIAL_INF_SHA256', 'FN_SERIAL_INF_PREVIOUS_SHA256', 'FN_SERIAL_INF_0200_SHA256', 'FN_SERIAL_INF_0210_SHA256', 'FN_SERIAL_INF_0220_SHA256',
                     'INST_FNAME_CHARS', 'INST_NAME_REC_CHARS']:
            if name.startswith('PRNMON') and not prnmon_feature(text):
                continue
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
        for declaration in (r'^#define INF_(?:PORTS|MULTIPORT)_GUID [^\n]+',
                            r'^#define INF_SERIAL_(?:RECEIPT|NAME_CHARS|RELEASE_ATTEMPTED|RESTART_OWED|PORTS_OWED|PORTS_KEY) [^\n]+',
                            r'^static const char \*const infSerialValues\[\].*?^\};',
                            r'^typedef struct INF_SERIAL_MOVE .*?^\} INF_SERIAL_MOVE;',
                            r'^typedef LONG \(WINAPI \*PFN_COMDB_[^\n]+'):
            chunks.extend(re.findall(declaration, text, re.M | re.S))
        for first in ('INF_REFRESH_PRUNE', 'INF_TARGET_NONE'):
            chunks.append(re.search(r'^enum \{\n    ' + first + r',.*?^\};',
                                    text, re.M | re.S).group())
        for name in ['OTHREC', 'FNCTX', 'WIPEND', 'UN9X', 'VSD_DELETE', 'LATE_INF', 'CONTROLLER_INF_JOURNAL', 'STALE_USB_9X', 'STALE_USB_SCAN', 'FN_IMAGE', 'FN_BIND_9X', 'FN_SIGNER', 'PRNMON']:
            if name == 'PRNMON' and not prnmon_feature(text):
                continue
            chunks.append(re.search(r'^typedef struct _' + name +
                                    r' \{.*?^\} ' + name + r';',
                                    text, re.M | re.S).group())
        chunks.append(re.search(r'^static const FN_IMAGE fnImages\[\].*?^\};',
                                text, re.M | re.S).group())
    if route == 'ntw':
        for name in ['NTW_VER', 'NTW_DEF', 'NTW_PLAN', 'NTW_UN', 'NTW_REMOVE', 'NTW_NET_UNDO']:
            chunks.append(re.search(r'^typedef struct _' + name + r' \{.*?^\} ' + name + r';', text, re.M | re.S).group())
        chunks.append(re.search(r'^enum \{ SET_ANY.*?;', text, re.M).group())
        defs = re.search(r'^static const NTW_DEF ntwDefs\[\].*?^#define NTW_AUDIO_FIRST[^\n]+', text, re.M | re.S).group()
        chunks.insert(2, defs)
        chunks.append(re.search(r'^struct _NTW_PREPARED \{.*?^\};',
                                text, re.M | re.S).group())
        chunks.append('#define NTW_UN_SPARE 8')
        chunks.append('#define NTW_REC_CAP 16384')
        chunks.append(re.search(r'^#define NTW_SOUND_MANUAL (?:.*\\\n)*.*$', text.replace('\r\n', '\n'), re.M).group())
        chunks.append(re.search(r'^#define NTW_SERIAL_PORTS[^\n]+', text, re.M).group())
    if route == 'w95w':
        chunks.append(re.search(r'^enum \{ W95_BY_NAME_KEEP_SERIAL.*?;$',
                                text, re.M).group())
        chunks.extend(re.findall(r'^static const char retiredNet[^\n]+', text, re.M))
        chunks.append(re.search(r'^#define RETIRED_NET_VALUE[^\n]+', text, re.M).group())
        chunks.append(re.search(r'^#define W95_PAGE[^\n]+', text, re.M).group())
        chunks.append(re.search(r'^#define W95_PRN_KEY[^\n]+', text, re.M).group())
        chunks.append(re.search(r'^#define W95_HID_SKIP.*?^enum \{ HID_UNREAD[^\n]+',
                                text, re.M | re.S).group())
        chunks.append(re.search(r'^typedef enum _W95_NET_OP \{.*?^\} W95_NET_OP;',
                                text, re.M | re.S).group())
        held = re.search(r'^static unsigned char recBytes\[.*?^static DWORD recBytesLen;', text, re.M | re.S)
        if held:
            chunks.append(held.group())
        proved = re.search(r'^static char prnProved\[.*?^static char prnProvedHash\[65\];',
                           text, re.M | re.S)
        if proved:
            chunks.append(proved.group())
        source = re.search(r'^static int recFrom;.*?^static DWORD recFromLen;', text, re.M | re.S)
        if source is None:
            source = re.search(r'^static int recFrom;[^\n]*', text, re.M)
        if source:
            chunks.append(source.group())
            chunks.append('#define W95_HAS_RECFROM 1')
        chunks.append(re.search(r'^static int pfwPresent;.*?^static int nInfNew;',
                                text, re.M | re.S).group())
    # Types precede fixture declarations; bodies follow them.
    (stage / ('ext_' + route + '_types.h')).write_bytes(('\r\n'.join(chunks) + '\r\n').encode('ascii'))
    chunks = []
    if route == 'eng' and prnmon_feature(text):
        check_prnmon_inventory((root / 'src/installer/rdcu_inst_core.c').read_text(encoding='ascii'))
    for name in names:
        if name in PRNMON_NAMES and not prnmon_feature(text):
            continue
        if name == 'record_take_up' and 'static int record_take_up(' not in text:
            continue
        body = function(text, route, name)
        if route == 'eng' and name in ('fn_value', 'fn_record', 'fn_begin_io',
                                        'fn_begin_image', 'fn_copy_io',
                                        'fn_complete_io', 'fn_remove_image'):
            body = body.replace(name + '(', name + '_tx(', 1)
        if route == 'w95w' and name == 'ctl_read':
            body = body.replace('ctl_read(', 'real_ctl_read(', 1)
        if route == 'w95w' and name in ('record_read_at', 'record_read', 'record_take_up'):
            # The real record reader beside the fixture's (record 0250).
            body = body.replace('record_read_at(', 'real_record_read_at(')
            body = body.replace('record_read(int take)', 'real_record_read(int take)', 1)
        if route == 'eng' and name == 'mw_values_remove':
            body = body.replace('mw_values_remove(', 'mw_values_remove_real(', 1)
        if route == 'eng' and name == 'pdr_install_row':
            body = body.replace('pdr_install_row(', 'pdr_install_real_row(', 1)
        chunks.append(body)
        if route == 'eng' and name == 'controller_inf_put':
            chunks.append(re.search(r'^static const INST_PDR_IO controllerInfIo .*?^\};',
                                    text, re.M | re.S).group())
            chunks.append(re.search(r'^static const char uasInf9x\[\].*?;',
                                    text, re.M).group())
            chunks.append(re.search(r'^static const char \*const storInf9x\[2\].*?^\};',
                                    text, re.M | re.S).group())
            chunks.append(re.search(r'^static int storInfRestored;', text, re.M).group())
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
        print_plan = function(text, 'eng', 'print_plan')
        start = print_plan.index('} else if (d->Inf >= 0 && d->Runs &&\n')
        end = print_plan.index('        if (d->Action == INST_ACT_ORPHAN)', start)
        chunks.append('static void restage_print_device(const DEVREC *d)\n{\n'
                      '    if (d->Refused) {\n        ' + print_plan[start:end] + '}')
        # Exercise the 9x install's trigger cleanup before the install routes split.
        install = function(text, route, 'run_install_9x')
        preamble = install.split('    unsigned mask;\n', 1)[1].split('    if (tools_only_run())', 1)[0]
        chunks.append('static int uas_boot_install_preamble(void)\n{\n' +
                      preamble + '    return INST_EXIT_DONE;\n}')
        # Run the production copy branch with the real mask and journal code.
        copy_start = install.index('    if (!begin_move())')
        copy_start = install.index('\n    }\n', copy_start) + len('\n    }\n')
        copy_end = install.index('    } else {\n        prog_copy_retire();', copy_start)
        copy_branch = install[copy_start:copy_end]
        if not re.match(r'\s*mask = flat_copy_mask_9x\(mask\);\s*if \(mask != 0\)', copy_branch):
            raise SystemExit('run_install_9x must use flat_copy_mask_9x before branching on the copy mask')
        chunks.append('static int run_install_9x_copy(unsigned mask)\n{\n' +
                      copy_branch + '    }\n    return INST_EXIT_DONE;\n}')
        # Use the result expression at the normal end of the NT install.
        install = function(text, route, 'run_install_nt').split('\nstopped:', 1)[0]
        finish = install.rsplit('    return ', 1)[1]
        chunks.append('static int nt_install_result(void)\n{\n    return ' + finish + '}')
    if route == 'eng':
        body = function(text, route, 'names_one')
        (stage / 'ext_eng_names.h').write_bytes((body + '\n').replace('\n', '\r\n').encode('ascii'))
    if route == 'ntw':
        chunks.extend(nt_boot_steps(text))
    if route == 'eng':
        chunks.extend(function(text, route, name) for name in
                      ('steps_add_id', 'steps_add', 'steps_why', 'uas_fix', 'print_uas_fix',
                       'cd_folder', 'controller_listed', 'steps_9x'))
    (stage / ('ext_' + route + '_body.h')).write_bytes(('\r\n\r\n'.join(chunks) + '\r\n').replace('\r\r\n','\r\n').encode('ascii'))

# The hosted window's coordinator runs against both the engine and NT IO
# fakes. Its Windows types already come from the fixture.
ntwf = (root / 'src/installer/rdcu_inst_ntwf.c').read_text(encoding='ascii')
ntwf = ntwf[ntwf.index('int inst_ntwf_use('):]
(stage / 'ext_ntwf_body.h').write_bytes(ntwf.replace('\n', '\r\n').encode('ascii'))

wwdmw = (root / 'src/installer/rdcu_inst_wwdmw.c').read_text(encoding='ascii')
wwdmw = '\n\n'.join(function(wwdmw, 'wwdmw', name) for name in (
    'ww_absent', 'ww_value', 'ww_file', 'ww_file_fn', 'ww_check', 'inst_wwdm_95_image'))
(stage / 'ext_wwdmw_body.h').write_bytes((wwdmw + '\n').replace('\n', '\r\n').encode('ascii'))

eng = (root / 'src/installer/rdcu_inst_eng.c').read_text(encoding='ascii')
wiz = (root / 'src/installer/rdcuwiz.c').read_text(encoding='ascii')
# test_ext_cut.c: the copies' own code, against a real folder.
cut_names = ('read_file', 'file_state', 'delete_file', 'same_file3', 'same_file', 'make_dirs', 'local_copy_name',
             'cls_path', 'cls_folder', 'offer_parent', 'serial_inf_name', 'serial_inf_older', 'have_disk_entry', 'have_disk_hash',
             'have_disk_parent', 'flat_missing', 'flat_entry', 'flat_find', 'flat_listed3', 'flat_listed',
             'flat_join', 'flat_delete', 'flat_journal_file', 'offer_prune', 'have_disk_delete', 'flat_remove_list',
             'local_committed', 'flat_drop_work', 'flat_tag', 'flat_check_one', 'flat_free_one', 'flat_move_in',
             'local_remove', 'check_one', 'list_flush', 'copy_one', 'cut_bytes', 'cut_form', 'cut_match_one',
             'local_cut', 'cut_drop_one', 'cut_serial', 'local_mend_one', 'flat_media_inf', 'flat_inf_bytes',
             'flat_inf_copy', 'flat_file_matches', 'make_local_copy', 'make_flat_copy', 'flat_select')
cut_types = [re.search(r'^typedef struct _' + name + r' \{.*?^\} ' + name + ';', eng, re.M | re.S).group()
             for name in ('COPY_CTX', 'CUT_CTX')]
cut_types.insert(0, re.search(r'^static const char \*const instInfFile\[.*?^\};', eng, re.M | re.S).group())
cut_code = [function(eng, 'eng', name) for name in cut_names]
cut_heads = [text[:text.index('\n{')] + ';' for text in cut_code]
(stage / 'ext_cut_body.h').write_bytes(
    ('\n\n'.join(cut_types + cut_heads + cut_code) + '\n').replace('\n', '\r\n').encode('ascii'))
w95_window = [function(wiz, 'wiz', 'w95_wiz_ask')]
w95_window += [function(eng, 'eng', name) for name in
               ('w95_pfw_mailbox_ready', 'w95_pfw_run', 'w95_remove_devices', 'w95_begin', 'inst_eng_w95_window',
                'inst_eng_read', 'inst_eng_guard_release', 'inst_eng_plan')]
(stage / 'ext_eng_w95_window.h').write_bytes(
    ('\n\n'.join(w95_window) + '\n').replace('\n', '\r\n').encode('ascii'))
(stage / 'ext_eng_pkg_path.h').write_bytes(
    (function(eng, 'eng', 'pkg_join') + '\n\n' + function(eng, 'eng', 'pkg_path') +
     '\n').replace('\n', '\r\n').encode('ascii'))
readback_defs = [re.search(r'^#define ' + name + r'[^\n]*', eng, re.M).group()
                 for name in ('CHANGED_WINDOWS_RESTART', 'CHANGED_HELPER_LOAD',
                              'INST_PROB_NEED_RESTART', 'UPG_ABSENT', 'UPG_UNREAD')]
readback_defs += [function(eng, 'eng', name) for name in
                  ('inf_path_is_ours', 'reached', 'was_changed', 'result_bound',
                   'result_ok', 'take_restart_ok', 'take_listed', 'take_ok',
                   'take_check_new', 'tunnel_restart_hint', 'check_results',
                   'upg_enum_path', 'upg_drv_key', 'upg_binding', 'upg_status',
                   'upg_started', 'upg_target', 'upg_dev_apply')]
(stage / 'ext_eng_readback.h').write_bytes(
    ('\r\n\r\n'.join(part.replace('\n', '\r\n') for part in readback_defs) +
     '\r\n').encode('ascii'))
probe_state = re.search(r'^static char unaProbePath.*?^static volatile LONG unaProbeFound;',
                        eng, re.M | re.S).group()
(stage / 'ext_eng_una_check.h').write_bytes(
    ('\n\n'.join([probe_state, function(eng, 'eng', 'una_probe'),
                     function(eng, 'eng', 'windows_usb_files_9x'),
                     function(eng, 'eng', 'inst_eng_una_check')]) + '\n')
    .replace('\n', '\r\n').encode('ascii'))
ehci_types = [re.search(r'^#define ' + name + r'[^\n]*', eng, re.M).group()
              for name in ('STK_EHCI_IDS', 'STK_INCLUDES')]
ehci_types += [re.search(r'typedef struct _' + name + r' \{[^}]+\} ' + name + ';',
                         eng).group() for name in ('STK_OSVEX', 'STK_INCL')]
ehci_scan = [function(eng, 'eng', name) for name in
             ('stk_incl_load', 'stk_incl_free', 'stk_ehci_read')]
stack_read = function(eng, 'eng', 'stk_read')
offer = stack_read[stack_read.index('    stk_ehci_read(&stkEhciSys);'):
                   stack_read.index('    inst_stk_ehci_log(')]
ehci_scan += ['static void read_ehci_offer(void)\n{\n    int stkMore = 0;\n' + offer + '}']
(stage / 'ext_eng_ehci_offer.h').write_bytes(
    ('\n\n'.join(ehci_types + ehci_scan) + '\n').replace('\n', '\r\n').encode('ascii'))
(stage / 'ext_eng_upgrade_removal.h').write_bytes(
    ('\r\n\r\n'.join(function(eng, 'eng', name).replace('\n', '\r\n')
                    for name in ('upg_entry_add', 'upg_entry_visit', 'upg_entries_read',
                                 'upg_entry_remove')) + '\r\n').encode('ascii'))
chunks = [function(eng, 'eng', name) for name in
          ('mk_delete_log', 'inf_unused', 'remove_own_infs', 'finish_remove_tray',
           'finish_remove_machine', 'finish_remove', 'stop_uninstall_manual',
           'stop_uninstall', 'uas_unit_absent_nt', 'remove_uas_phantoms_nt',
           'svc_delete_state', 'svc_state', 'fn_uas_deferral', 'unj_uas_boot_gone',
           'run_uninstall_nt', 'unj_record_stop')]
# Exercise the real row guards with the same service and file lists.
sweep_start = eng.index('static const char *const instServices[] = {')
sweep_end = eng.index('/* Section 9.2 steps 5 and 6.', sweep_start)
sweep = (eng[sweep_start:sweep_end] +
         function(eng, 'eng', 'remove_services_and_files'))
(stage / 'ext_eng_uninstall_sweep.h').write_bytes(
    (sweep + '\n').replace('\n', '\r\n').encode('ascii'))
uninstall = function(eng, 'eng', 'run_uninstall_9x_locked')
confirm = uninstall.index('    if (!go_on())')
recover = uninstall.index('    if (!recover_controller_inf_9x()', confirm)
chunks.append('static int uas_boot_uninstall_confirm(void)\n{\n' +
              uninstall[confirm:recover] + '    return INST_EXIT_DONE;\n}')
(stage / 'ext_eng_uninstall_body.h').write_bytes(
    ('\n\n'.join(chunks) + '\n').replace('\n', '\r\n').encode('ascii'))

# The whole 98 SE and ME uninstall under fixture I/O (design record 0250).
(stage / 'ext_eng_uninstall9x.h').write_bytes(
    (uninstall.replace('run_uninstall_9x_locked(', 'real_run_uninstall_9x_locked(', 1)
     + '\n').replace('\n', '\r\n').encode('ascii'))

# Run the Windows-facing uninstall gates under fixture I/O.
queue_files = re.search(r'^static const char \*const unjDriverFiles\[\] = \{.*?^\};',
                        eng, re.M | re.S).group()
chunks = [queue_files, function(eng, 'eng', 'uninstall_hold_end'),
          function(eng, 'eng', 'uninstall_phases').replace(
              'uninstall_phases(', 'real_uninstall_phases(')]
for name in ('unj_path_prefix', 'unj_short_path', 'unj_under', 'unj_system_file',
             'unj_queue', 'unj_relaunch_launcher', 'unj_machine_close',
             'un_route_clean', 'take_up_before_setup', 'unj_end_intent', 'unj_interactive'):
    chunks.append(function(eng, 'eng', name).replace('unj_queue(', 'real_unj_queue('))
(stage / 'ext_eng_uninstall_regressions.h').write_bytes(
    ('\n\n'.join(chunks) + '\n').replace('\n', '\r\n').encode('ascii'))

(stage / 'ext_eng_webcam_removal.h').write_bytes(
    (function(eng, 'eng', 'vid_nodes_remove').replace('vid_nodes_remove(', 'real_vid_nodes_remove(')
     + '\n').replace('\n', '\r\n').encode('ascii'))

(stage / 'ext_eng_fin_node.h').write_bytes(
    ('\n\n'.join(function(eng, 'eng', name) for name in
                 ('find_in_set', 'legacy_node_remove', 'unj_remove_fin_node',
                  'inst_unj_remove_fin_node', 'inst_unj_wait_remove_fin_node'))
     + '\n').replace('\n', '\r\n').encode('ascii'))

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
layout = ['page_redraw', 'text_h', 'comp_stor_h',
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

# Exercise the engine's early return before OS dispatch using the parsed
# switches and a simulated version reading.
engine = (root / 'src/installer/rdcu_inst_eng.c').read_text()
engine = engine[engine.index('\nint inst_eng_begin(int argc, char **argv)\n'):]
gate = re.search(r'^(#ifdef RDCU_SCOPE_98UP\n    if \(opts\.Audio.*?\n#endif\n)'
                 r'(?=    if \(osv\.dwPlatformId == VER_PLATFORM_WIN32_WINDOWS\) \{)',
                 engine, re.M | re.S).group(1)
(stage / 'ext_audio_engine.h').write_bytes(gate.replace('\n', '\r\n').encode('ascii'))

def read_pinned_uas(git, pin):
    uas_paths = ("src/basic/uas/rdcuas.inf", "src/class/uas/rdcuas.inf")
    pinned_paths = subprocess.check_output(
        git + ["ls-tree", "-r", "--name-only", pin, "--", *uas_paths],
        text=True, encoding="ascii").splitlines()
    uas_inf = next((path for path in uas_paths if path in pinned_paths), None)
    if uas_inf is None:
        raise SystemExit(f"Function-driver pin {pin} has no rdcuas.inf")
    return subprocess.check_output(git + ["show", f"{pin}:{uas_inf}"])


def check_uas_layouts():
    basic = "src/basic/uas/rdcuas.inf"
    legacy = "src/class/uas/rdcuas.inf"
    git = ["git", "-C", "fixture"]
    blob = b"[Version]\r\n"
    for paths, selected in (([legacy, basic], basic), ([legacy], legacy)):
        listing = "\n".join(paths) + "\n"
        with patch.object(subprocess, "check_output", side_effect=[listing, blob]) as run:
            result = read_pinned_uas(git, "fixture-pin")
        expected = [
            call(git + ["ls-tree", "-r", "--name-only", "fixture-pin", "--", basic, legacy],
                 text=True, encoding="ascii"),
            call(git + ["show", f"fixture-pin:{selected}"]),
        ]
        if result != blob or run.call_args_list != expected:
            raise SystemExit(f"Pinned UAS fixture failed to read {selected}")


check_uas_layouts()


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
if release_data.startswith("#define HAVE_PINNED_UAS_RELEASE 0"):
    print("SKIP signed x64 UAS auto-restage and reuse: pinned INF, SYS and CAT unavailable.")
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
# The earlier releases' NT INFs, each listed by digest. A shallow class
# checkout may lack these commits; each one absent is skipped by name.
lineage_names = ("rdcuflpn.inf", "rdcurnds.inf", "rdcucdc.inf", "rdcucdcm.inf",
                 "rdcupad2.inf", "rdcupadx.inf", "rdcumidi.inf", "rdcuaud.inf")
# The INFs are kept as files beside the suite: as C literals, they pass
# the old compiler's heap limit.
lineage_rows = []
if class_dir.is_dir():
    for release in ("254e12b4", "ee353977", "dae92275"):
        if subprocess.run(git + ["cat-file", "-e", release + "^{commit}"],
                          capture_output=True).returncode != 0:
            print(f"SKIP earlier INF digests of {release}: the class checkout lacks it.")
            continue
        paths = subprocess.check_output(
            git + ["ls-tree", "-r", "--name-only", release, "--", "releases"],
            text=True, encoding="ascii").splitlines()
        for name in lineage_names:
            found = [p for p in paths if p.endswith(f"/nt-x86/{name}")]
            if len(found) > 1:
                raise SystemExit(f"{release} has more than one nt-x86 {name}")
            for path in found:
                blob = subprocess.check_output(git + ["show", release + ":" + path])
                kept = f"lineage-{hashlib.sha256(blob).hexdigest()}.inf"
                (stage / kept).write_bytes(blob)
                lineage_rows.append(f'    {{ "{name}", "{kept}" }},')
# Every released kit from 0.1.8.0 on: each of these INFs it carries must have
# its digest in Setup's table, so a release that is not recorded there fails.
# A new release folder therefore fails this suite until its rows are added.
kit_names = lineage_names + ("rdcuser2.inf", "rdcuser9.inf", "rdcuvdu.inf")
kits = 0
for kit in sorted((root / "releases").iterdir()):
    parts = kit.name.split(".")
    if not kit.is_dir() or not all(x.isdigit() for x in parts) or tuple(map(int, parts)) < (0, 1, 8, 0):
        continue
    kits += 1
    # The kit's own inventory says which of them it carries, so that a file
    # missing from the folder fails too.
    listed = {}
    for line in (kit / "SHA256.TXT").read_text(encoding="ascii").splitlines():
        digest, _, name = line.partition("  ")
        if name.rsplit("/", 1)[-1].lower() in kit_names:
            listed[name] = digest
    if not listed:
        raise SystemExit(f"{kit.name}: SHA256.TXT lists none of the INFs Setup knows by digest")
    for name, digest in sorted(listed.items()):
        blob = (kit / name).read_bytes()
        if hashlib.sha256(blob).hexdigest() != digest:
            raise SystemExit(f"{kit.name}/{name} is not the file SHA256.TXT lists")
        leaf = name.rsplit("/", 1)[-1].lower()
        kept = f"lineage-{digest}.inf"
        (stage / kept).write_bytes(blob)
        row = f'    {{ "{leaf}", "{kept}" }},'
        if row not in lineage_rows:
            lineage_rows.append(row)
if not kits:
    raise SystemExit("no released kit from 0.1.8.0 on under releases/")
# The serial port VxD and its INF of every kit that carries the VxD: Setup
# replaces and removes these files only when it knows their digest.
serial_kit_rows = []
for listing in sorted((root / "releases").glob("*/SHA256.TXT")):
    digests = {}
    for line in listing.read_text(encoding="ascii").splitlines():
        digest, _, name = line.partition("  ")
        digests[name] = digest
    if "USBDRV/serial/98-me/rdcusrpd.vxd" in digests:
        serial_kit_rows.append('    {{ "{}", "{}" }},'.format(
            digests["USBDRV/serial/98-me/rdcuser9.inf"], digests["USBDRV/serial/98-me/rdcusrpd.vxd"]))
if not serial_kit_rows:
    raise SystemExit("no released kit under releases/ carries the serial port VxD")
(stage / "serial_kits.h").write_bytes(
    "".join(row + "\r\n" for row in serial_kit_rows).encode("ascii"))
(stage / "lineage_infs.h").write_bytes(
    "".join(row + "\r\n" for row in lineage_rows).encode("ascii"))
def c_inf(blob):
    return "\n".join("        " + json.dumps(line.decode("ascii"))
                     for line in blob.splitlines(keepends=True))


serial_prior = "USBDRV/serial/nt-x86/rdcuser2.inf"
(stage / "serial_previous_inf.h").write_text(
    c_inf((root / "releases/0.1.9.0" / serial_prior).read_bytes()) + "\n", encoding="ascii")
# The 0.1.7.0 stand-alone serial kit's INF, kept as a fixture: a pinned
# class checkout can be a shallow clone without that release commit. Where
# the checkout has the commit, the fixture must be its exact bytes.
serial_kit = "b6d5359ca16d76fcfa7c24823cc2a18f9e75d5c4"
serial_kit_inf = (root / "tests/host/fixtures/serial-kit-0170-rdcuser2.inf.txt").read_bytes()
if hashlib.sha256(serial_kit_inf).hexdigest() != "befe536712a444b767b9b8bf7bfbaeedef41d6a5172b6da2fc119a81311b4e65":
    raise SystemExit("tests/host/fixtures/serial-kit-0170-rdcuser2.inf.txt is not the 0.1.7.0 kit's INF")
serial_kit_path = serial_kit + ":releases/serial/nt-x86/rdcuser2.inf"
if class_dir.is_dir() and subprocess.run(git + ["cat-file", "-e", serial_kit_path],
                                          capture_output=True).returncode == 0:
    blob = subprocess.check_output(git + ["show", serial_kit_path])
    if blob != serial_kit_inf:
        raise SystemExit("the 0.1.7.0 kit's INF in the class checkout differs from its fixture")
elif class_dir.is_dir():
    print("SKIP 0.1.7.0 serial INF cross-check: the class checkout lacks it; the fixture's digest is used.")
prior_rows.append('    { "rdcuser2.inf",\n' + c_inf(serial_kit_inf) + " },")
for path in sorted((root / "releases").glob("*/" + serial_prior)):
    prior_rows.append('    { "rdcuser2.inf",\n' + c_inf(path.read_bytes()) + " },")
(stage / "prior_refresh_infs.h").write_bytes(
    ("\n".join(prior_rows) + "\n").replace("\n", "\r\n").encode("ascii"))
