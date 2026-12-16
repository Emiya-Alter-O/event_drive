//utf-8
#ifndef EDA_EVENT_H
#define EDA_EVENT_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

static inline uint32_t eda_crit_enter(void)
{
    uint32_t pm;
    __asm volatile ("mrs %0, primask" : "=r" (pm) :: "memory");
    __asm volatile ("cpsid i" ::: "memory");
    return pm;
}

static inline void eda_crit_exit(uint32_t pm)
{
    __asm volatile ("msr primask, %0" :: "r" (pm) : "memory");
}

#define ENTER_CRITICAL()    eda_crit_enter()
#define EXIT_CRITICAL(x)    eda_crit_exit(x)

typedef enum
{
    SIG_IDLE = 0, //空闲信号
    SIG_TICK,           // 系统滴答心跳    
    SIG_KEY_PRESS,      // 按键按下    
    SIG_UART_DATA,      // 串口收到数据    
    SIG_TIMEOUT,        // 定时器超时

    SIG_USER_START = 100, //用户自定义信号起始值

    SIG_ENTRY_STATE = SIG_USER_START-2,
    SIG_EXIT_STATE = SIG_USER_START-1,
}eda_signal_t;

typedef struct
{
    eda_signal_t signal; //信号类型
    void *param;         //信号参数
}eda_event_t;

bool event_post(eda_signal_t sig, void *param);
bool event_get(eda_event_t* event);
bool event_pending(void);
uint32_t event_dropped(void);

#ifdef __cplusplus
}
#endif

#endif