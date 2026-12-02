# 0156. Remote WHPX placement for the release gates

Status: proposed under the maintainers' blanket decision.

Plan, submit and run take --place with comma-separated leg and placement
pairs. Apply overrides only to selected, runnable legs. Keep catalog
placements when planning without a site. TCG-only guests prefer remote-tcg
(box3) and can use box2 through an explicit override or when the planning
site omits remote-tcg and supplies box2 (maintainers). This fallback applies
only to legs without an explicit override. On box2 these guests always use
TCG. Local placement also runs TCG-only guests, under TCG, for release-gate runs while the local ten-minute CPU load is below about 75 percent, the same guest gate as elsewhere (maintainers agreed; the original text refused them). Box2 also accepts the WHPX
profiles for Windows XP x86, Vista x86, 7, 8.x and 10, and refuses unknown
profiles. The planner and wrappers resolve the accelerator by placement and
guest from placement.json, and reject a site accelerator that conflicts with
that choice.

Stage each placement once. Use the placement's site settings and queue
key for submission and its fetch command for collection. Record explicit
overrides and fallback placements in the staged site so wrappers can
check the effective placement against the queue key. Use the QEMU rig's
existing WHPX startup fallback for WHPX-capable guests. Keep the local
round marker for all submissions.
Preserve the standalone xHCI98 queue interface and the default placements
and accelerator choices of existing release gate legs. The standalone
xHCI98 wrapper reads its remote stage roots from the placement table.
On the box2 tree it previews the guest's accelerator and requires a gate
site for a queued run. A gate site supplies the placement and queue key independently of
the stage path. An unknown placement or missing placement.json is a rig
error.

Exercise plans, staging, queue routing, acceleration, collection and the
round marker with host fixtures. Cover TCG on box2 and on local for each TCG-only
family, WHPX on box2 for capable guests, and local refusal of a site forcing WHPX for a TCG-only guest. Check that
wrappers refuse sites forcing WHPX for a TCG-only guest before launch.
Compare default plans byte for byte and run the guest gate host suites
and repository text and list checks.
