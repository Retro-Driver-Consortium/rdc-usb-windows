# 0207. Correct release-prep guest rig checks

Status: agreed for the directed rig corrections.

The Windows 98 SE stress worker uses distinct names for the dirty-data
sampling flag and procedure. Both samples still bracket the forced UAS
load and removal as described in record 0167. Run the worker's SDTEST
fixture through the Windows scripting host so a compilation failure
fails the host suite.

After a matching exit 4 on the first NT uninstall, accept matching
serial and installer-log receipts of exit 0 or exit 3 on the second
pass. Exit 3 requires a restart to finish removal. Both exits still
require the final desktop, controller, keyboard and clean inventory
evidence from the post-uninstall boot. Check both accepted exits,
mismatched and unsupported receipts, residue and unread inventory.

The forced-removal reporter resolves both rig import directories under
isolated Python. Exercise its command line from outside the worktree
with three evidence directories.
