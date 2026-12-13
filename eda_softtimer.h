//utf-8
#ifndef EDA_SOFTTIMER_H
#define EDA_SOFTTIMER_H

#include "eda_list.h"
#include "eda_event.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*softtimer_callback_t)(void *context);
typedef uint32_t (*softtimer_tick_fn)(void);

typedef struct 
{
    eda_list_node_t node;          // 链表节点

    uint32_t timeout;              // 超时时间 
    uint32_t time;                 // 周期时间
    uint32_t cnt;                  // 运行次数
    uint32_t cnt_init; 
    bool is_running;               // 是否在运行中
    bool is_periodic;              // 是否周期运行

    softtimer_callback_t callback; // 回调函数
    void *context;                 // 上下文参数
}eda_softtimer_t;

typedef eda_softtimer_t* softtimer_handle_t;

void softtimer_init(softtimer_tick_fn get_tick);
void softtimer_set(softtimer_handle_t timer, uint32_t time, uint32_t cnt, softtimer_callback_t cb, void* ctx);
void softtimer_stop(softtimer_handle_t timer);
void softtimer_start(softtimer_handle_t timer);
void softtimer_restart(softtimer_handle_t timer);
void softtimer_update(void);
uint32_t softtimer_get_tick(void);


#ifdef __cplusplus
}
#endif

#endif