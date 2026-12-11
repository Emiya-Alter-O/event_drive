//utf-8
#include "eda_fsm.h"
#include <stddef.h>

void eda_fsm_init(eda_fsm_t *fsm, eda_state_func initial_state, void *context)
{
    if(initial_state == NULL)
    {
        return;
    }

    fsm->current_state = initial_state;
    fsm->context = context;

    eda_event_t e_entey = {.signal = SIG_ENTRY_STATE};

    fsm->current_state(fsm, &e_entey);
}

void eda_fsm_dispatch(eda_fsm_t *fsm, eda_event_t const*event)
{
    if(fsm->current_state == NULL)
    {
        return;
    }

    eda_state_func source_state = fsm->current_state;
    eda_trans_result res = fsm->current_state(fsm, event);

    if(res == TRANS_TRANSITION)
    {
        eda_event_t e_exit = {.signal = SIG_EXIT_STATE};
        source_state(fsm, &e_exit);

        eda_event_t e_entey = {.signal = SIG_ENTRY_STATE};
        fsm->current_state(fsm, &e_entey);
    }
}

eda_trans_result eda_fsm_transition(eda_fsm_t *fsm, eda_state_func new_state)
{
    fsm->current_state = new_state;
    return TRANS_TRANSITION;
}