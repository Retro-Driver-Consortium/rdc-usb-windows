/* Revocation cases for the full MAC host harness.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

static void testRevokedStartupOpen(int timeout)
{
    unsigned notices = detachNotices, runs = runCalls, closes = lookupCloses;
    unsigned destroys = coreDestroys, timers = initializedTimers, detaches = detachCalls;
    RDCU31_STATUS status;
    RDCU31_ADAPTER *old;

    configuredWait = 1;
    advanceClock = 1;
    revokeOpen = 1;
    /* On the last poll, the deadline sends the pending Open to final cleanup. */
    attachPending = timeout ? 63 : 0;
    status = registered.AddAdapterHandler(&registered, &registered, NULL);
    advanceClock = 0;

    CHECK(!revokeOpen && runCalls == runs + 1 && detachCalls == detaches + 2);
    CHECK(detachNotices == notices + 1 && !held && irql == 0);
    if (timeout) {
        CHECK(status == RDCU31_ADAPTER_NOT_FOUND && !adapter && !allocations);
        CHECK(!lookup.Borrowed && lookupCloses == closes + 1 && coreDestroys == destroys + 1);
        CHECK(initializedTimers == timers);
    } else {
        CHECK(status == RDCU_NC_OK && adapter && !lookup.Gone);
        CHECK(lookupCloses == closes && initializedTimers == timers + 1);
    }

    old = adapter;
    if (old && status == RDCU_NC_OK) {
        registered.RemoveAdapterHandler(old);
        Rdcu31Free(old, sizeof(*old));
    } else if (old) {
        /* Let both cases report failures if the old edge retired the adapter. */
        Rdcu31Free(old->Core, sizeof(*old->Core));
        Rdcu31Free(old, sizeof(*old));
    }
}
