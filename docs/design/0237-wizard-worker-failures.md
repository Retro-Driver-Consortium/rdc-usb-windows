# 0237. Recover from Setup wizard worker failures

Requested regression correction for both installer release scopes.

A completed wizard job retries its completion post three times at
10 ms intervals. If the queue still rejects it, the worker clears the
same pending state as the normal completion handler and saves the result
for the sheet thread. The sheet's timer, or the Progress page's timer,
delivers the UI work. The worker leaves the controls alone. Cancel
requested during the reading still closes the sheet after the reading
ends. A completed read keeps its plan and the guard it needs to proceed
until Setup is closed or the plan is applied.

If the sheet cannot start a requested read, the read and both plan
results are refused. Welcome shows the draft in the shared wording
notes and keeps Next disabled. Successful reads use the existing pages
and button rules.

Stage the wizard's startup and completion code in the host upgrade
suite and inject transient and persistent completion-post failures and
a thread-start failure. Build both x86 release scopes.
