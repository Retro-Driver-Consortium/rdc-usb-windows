/* Halt rundown regression, using the Windows 95 NDIS edge fixture.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
static unsigned long RDCU95_API RunTimerThread(void *context)
{
    (void)context;
    Tick();
    return 0;
}

static void TestHaltWithConsumedExpiry(int deliverLate)
{
    unsigned beforeFree = freeCalls;
    unsigned beforeWait = waitCalls;
    unsigned beforeArms = armCalls;
    unsigned beforeCancels = cancelCalls;
    unsigned beforeLate = lateTimerCalls;

    CHECK(armed && !adapter->InTimer);
    /* NDIS consumes the VMM timer handle before deciding on delivery. */
    armed = 0;
    deliverLateTimer = deliverLate;
    phase = HALT;
    miniport.HaltHandler(adapter);
    CHECK(!lastTimerCancelled && cancelCalls == beforeCancels + 1);
    CHECK(waitCalls == beforeWait && armCalls == beforeArms);
    CHECK(lateTimerCalls == beforeLate + (unsigned)deliverLate);
    CHECK(freeCalls == beforeFree + 2 && !fakeLookup.Live && !timerProc);
    CHECK(cancelledAt < detachedAt && detachedAt < destroyedAt &&
          destroyedAt < closedAt && closedAt < freedAt);
    deliverLateTimer = 0;
    adapter = 0;
}

static void TestHaltWithRunningTimer(int pauseRearm)
{
    unsigned beforeFree, beforeClose, beforeWait, beforeArms, beforeCancels;
    unsigned expectedWait;

    StartAdapter();
    Tick();
    CHECK(adapter->Attached && armed && !adapter->InTimer);
    /* Pause either in the body or after passing the rearm check.
     * Cancel cannot remove the running callback. */
    pauseTimerInArm = pauseRearm;
    timerEntered = CreateEventA(NULL, 0, 0, NULL);
    timerResume = CreateEventA(NULL, 0, 0, NULL);
    timerRunning = 1;
    timerThread = CreateThread(NULL, 0, RunTimerThread, NULL, 0, NULL);
    CHECK(timerEntered && timerResume && timerThread);
    if (WaitForSingleObject(timerEntered, 5000) != WAIT_OBJECT_0)
        exit(1);
    CHECK(!armed && adapter->InTimer);
    expectedWait = timerMs + 4;
    timerWaitsLeft = expectedWait;
    beforeFree = freeCalls;
    beforeClose = lookupCloseCalls;
    beforeWait = waitCalls;
    beforeArms = armCalls;
    beforeCancels = cancelCalls;
    phase = HALT;
    miniport.HaltHandler(adapter);
    CHECK(waitCalls == beforeWait + expectedWait && !timerWaitsLeft && !timerRunning);
    CHECK(cancelCalls == beforeCancels + 2 && lastTimerCancelled == pauseRearm);
    if (timerRunning)
        exit(1);
    CloseHandle(timerThread);
    CloseHandle(timerResume);
    CloseHandle(timerEntered);
    timerThread = timerResume = timerEntered = NULL;
    pauseTimerInArm = 0;
    CHECK(!armed && armCalls == beforeArms + (unsigned)pauseRearm && !timerProc && !timer);
    CHECK(lookupCloseCalls == beforeClose + 1 && !fakeLookup.Live);
    CHECK(freeCalls == beforeFree + 2 && destroyedAt < closedAt && closedAt < freedAt);
    adapter = 0;
}

static void TestHaltWithAdmittedCallback(void)
{
    PFW_STUB_SLOT *record = &PfwMailbox.Stubs.Slot[0];
    unsigned beforeWait, beforeFree, beforeOrphans, beforeReceives, beforeLogs;

    StartAdapter();
    Tick();
    resident = 1;
    record->Real.Receive = RealReceive;
    record->RealContext = adapter;
    record->Attached = 1;
    CHECK(PfwStubEnter(record));
    finishCallback = 15;
    beforeWait = waitCalls;
    beforeFree = freeCalls;
    beforeOrphans = orphanCalls;
    beforeReceives = lateReceives;
    beforeLogs = callbackWaitLogs;
    waitingClose = 1;
    phase = HALT;
    miniport.HaltHandler(adapter);
    CHECK(waitCalls == beforeWait + 15 && !finishCallback && callbackWaitLogs == beforeLogs + 1);
    CHECK(orphanCalls == beforeOrphans + 1 && lateReceives == beforeReceives + 1);
    CHECK(!armed && !fakeLookup.Live && freeCalls == beforeFree + 2 && !fakeCore.Host);
    CHECK(!record->Attached && !record->Active && !record->RealContext && !record->Real.Receive);
    PfwMailbox.Stubs.Entry.Receive(record, incoming, sizeof(incoming), 0);
    CHECK(lateReceives == beforeReceives + 1);
    adapter = 0;
    waitingClose = 0;
}
