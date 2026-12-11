//utf-8
#ifndef EDA_FSM_H
#define EDA_FSM_H

#include "eda_event.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct eda_fsm eda_fsm_t;

typedef enum
{
    TRANS_IGNORED = 0, //事件被忽略
    TRANS_HANDLED,      //
    TRANS_TRANSITION
}eda_trans_result;

typedef eda_trans_result(*eda_state_func)(eda_fsm_t *fsm, eda_event_t const *event);

struct eda_fsm
{
    eda_state_func current_state; // 当前状态函数指针
    void *context;                // 上下文数据指针
};

void eda_fsm_init(eda_fsm_t *fsm, eda_state_func initial_state, void *context); // 初始化有限状态机
void eda_fsm_dispatch(eda_fsm_t *fsm, eda_event_t const *event); // 分发事件给有限状态机
eda_trans_result eda_fsm_transition(eda_fsm_t *fsm, eda_state_func new_state); // 状态转换函数，切换到新的状态

#ifdef __cplusplus
}
#endif

#endif