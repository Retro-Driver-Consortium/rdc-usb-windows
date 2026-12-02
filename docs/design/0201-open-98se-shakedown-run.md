# 0201. Verify Run in the Windows 98 SE shakedown

Status: Agreed under the maintainers' blanket decision.

The first 98 SE Run command after installer readiness currently sends Win+R
and takes one screen reading after the key delay. A missing Run template
there produces a foreground-changed error even when no Run window was
ever confirmed. The archived failure ends on the bare shell with a busy
pointer. Its screen readings give no evidence of another foreground window.

Use the shared Run opener from record 0165 for the 98 SE shakedown. Allow it
to use the shakedown's structural desktop predicate from record 0199.
Poll for the verified Run caption and Open field after Win+R. If the first
attempt ends without confirmation, allow one further call to the opener.
The opener checks the current frame before any navigation key. Supply no
Start menu matcher because this leg has no verified 98 SE menu profile.

Use the shared per-input guard on the same freshly captured screen as the
leg's Run position and edit-focus observation. Keep the leg's clear-field,
caret, complete-command mask and final value checks. Save the last
observation when a Run transaction fails so a later cleanup screendump
cannot replace that evidence. The XP shakedown keeps its existing Run
path.

Replay the archived 98 SE shell and Run frames, including the failed
attempt's desktop. Exercise a delayed Run frame, a retry from a verified
desktop, and input withheld when the foreground changes. Run the library,
leg and screen host checks and preflight the two 98 SE queue jobs.
