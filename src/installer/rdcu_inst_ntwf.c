/* The hosted NT window keeps the backend's prepared work and the run
 * guard across the wizard pages (design record 0232, section 9). */

#include <windows.h>
#include <string.h>

#include "rdcu_inst_eng.h"
#include "rdcu_inst_ntw.h"
#include "rdcu_inst_wwdm.h"

int inst_ntwf_use(const NTW_RUN *r, int unattended)
{
    return r->Window && !unattended && !r->List && !r->Refused &&
           ((r->Kind == WWDM_SYS_NT3 &&
             (r->Minor == 51 || r->Minor == 50 || r->Minor == 10)) ||
            (r->Kind == WWDM_SYS_NT4 && r->Minor == 0));
}

int inst_ntwf_begin(NTW_WINDOW *w, const NTW_RUN *r, const NTW_FRONT *f,
                    int (*take)(void), void (*give)(void))
{
    memset(w, 0, sizeof(*w));
    w->Active = 1;
    w->Result = INST_EXIT_REFUSED;
    w->Run = *r;
    inst_copy(w->Found, r->Found != NULL ? r->Found : "", sizeof(w->Found));
    w->Run.Found = w->Found;
    memcpy(w->Tick, r->Tick, sizeof(w->Tick));
    memcpy(w->Untick, r->Untick, sizeof(w->Untick));
    w->Run.Tick = w->Tick;
    w->Run.Untick = w->Untick;
    w->Front = *f;
    w->Take = take;
    w->Give = give;
    return -1;
}

void inst_ntwf_end(NTW_WINDOW *w)
{
    inst_ntw_discard(w->Held);
    w->Held = NULL;
    w->Confirmed = 0;
    if (w->Result < 0) {
        w->Result = INST_EXIT_REFUSED;
    }
    if (w->Guarded) {
        w->Guarded = 0;
        w->Give();
    }
}

int inst_ntwf_read(NTW_WINDOW *w)
{
    NTW_CHOICES_STATE choices;

    /* A re-read replaces the preview, under the original guard. */
    inst_ntw_discard(w->Held);
    w->Held = NULL;
    w->Confirmed = 0;
    if (!w->Guarded) {
        w->Guarded = w->Take();
    }
    memset(&choices, 0, sizeof(choices));
    w->Result = w->Guarded ?
                inst_ntw_prepare(&w->Run, &w->Front, &w->Held, &choices) :
                INST_EXIT_REFUSED;
    if (w->Result < 0 && !w->Front.Reading()) {
        w->Result = INST_EXIT_REFUSED;
    }
    if (w->Result >= 0) {
        inst_ntwf_end(w);
    } else {
        w->Choices = choices;
    }
    return w->Result;
}

int inst_ntwf_plan(NTW_WINDOW *w, const int *selected)
{
    NTW_RUN before = w->Run;
    int tick[NTI_TYPES];
    int untick[NTI_TYPES];
    int i;
    int edit = 0;

    memcpy(tick, w->Tick, sizeof(tick));
    memcpy(untick, w->Untick, sizeof(untick));

    if (selected == NULL) {
        return w->Result;
    }
    for (i = 0; i < NTW_CHOICES; i++) {
        if (!w->Choices.Offered[i] || selected[i] == w->Choices.On[i]) {
            continue;
        }
        edit = 1;
        if (i < NTI_TYPES) {
            w->Tick[i] = selected[i];
            w->Untick[i] = !selected[i];
        } else if (i == NTW_C_TB) {
            w->Run.NoThunderbolt = !selected[i];
        } else if (i == NTW_C_NET) {
            w->Run.TbNet = selected[i];
            w->Run.NoTbNet = !selected[i];
        } else if (i >= NTW_C_SETS) {
            w->Run.Sets[i - NTW_C_SETS] = selected[i] ? 2 : 1;
        } else {
            w->Run.Audio = selected[i];
            w->Run.NoAudio = !selected[i];
        }
    }
    if ((edit || w->Held == NULL) && inst_ntwf_read(w) >= 0) {
        /* Keep the last choices usable when the edit could not be planned. */
        w->Run = before;
        memcpy(w->Tick, tick, sizeof(tick));
        memcpy(w->Untick, untick, sizeof(untick));
    }
    return w->Result;
}

int inst_ntwf_un_route(NTW_WINDOW *w)
{
    if (w->Run.Uninstall && w->Held != NULL) {
        return -1;
    }
    inst_ntwf_end(w);
    return INST_EXIT_REFUSED;
}

int inst_ntwf_ask(NTW_WINDOW *w)
{
    int code = w->Result;

    if (w->Held != NULL) {
        code = inst_ntw_confirm(&w->Run, &w->Front, w->Held);
    } else if (code < 0) {
        code = INST_EXIT_REFUSED;
    }
    w->Confirmed = code < 0;
    if (!w->Confirmed) {
        inst_ntwf_end(w);
    }
    return code;
}

int inst_ntwf_run(NTW_WINDOW *w, int uninstall)
{
    int code = INST_EXIT_REFUSED;

    if (w->Held != NULL && w->Confirmed && w->Run.Uninstall == uninstall) {
        code = inst_ntw_apply(&w->Run, &w->Front, w->Held);
    }
    inst_ntwf_end(w);
    return code;
}

/* Once Summary is shown, an optional question cannot change its plan. */
int inst_ntwf_answer(const NTW_WINDOW *w, int kind, int retry,
                      char *answer, size_t cap)
{
    int choice;

    switch (kind) {
    case INST_Q_TB: choice = NTW_C_TB; break;
    case INST_Q_NTAUDIO: choice = NTW_C_AUDIO; break;
    case INST_Q_TBNET: choice = NTW_C_NET; break;
    default: choice = -1; break;
    }
    if (!retry && cap >= 2 && w->Held != NULL && choice >= 0) {
        inst_copy(answer, w->Choices.On[choice] ? "Y" : "N", cap);
        return 1;
    }
    w->Front.Out("Setup declined a question that Summary could not answer.\n");
    return 0;
}
