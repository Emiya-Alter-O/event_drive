//utf-8
#include "eda_fsm.h"
#include <stddef.h>

void eda_fsm_init(eda_fsm_t *fsm, eda_state_func initial_state, void *context)
{
    if(initial_state == NULL || fsm == NULL)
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
    if(fsm == NULL || fsm->current_state == NULL || event == NULL)
    {
        return;
    }

    eda_state_func source_state = fsm->current_state;
    eda_trans_result res = fsm->current_state(fsm, event);
    uint8_t cnt = 0;

    while(res == TRANS_TRANSITION)
    {
        if(cnt++ > 10)
        {
            break;
        }

        eda_event_t e_exit = {.signal = SIG_EXIT_STATE, .param = event->param};
        source_state(fsm, &e_exit);
        source_state = fsm->current_state;

        eda_event_t e_entey = {.signal = SIG_ENTRY_STATE, .param = event->param};
        res = fsm->current_state(fsm, &e_entey);
    }
}

eda_trans_result eda_fsm_transition(eda_fsm_t *fsm, eda_state_func new_state)
{
    if (fsm == NULL || new_state == NULL)
    {

        return TRANS_IGNORED;
    }

    fsm->current_state = new_state;
    return TRANS_TRANSITION;
}