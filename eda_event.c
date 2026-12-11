//utf-8
#include "eda_event.h"

#include <stdbool.h>

// 定义最大缓存事件数量 (根据系统复杂度调整)
#define EVENT_QUEUE_SIZE 32

// 静态分配队列空间
static eda_event_t event_buffer[EVENT_QUEUE_SIZE];
static volatile uint32_t head = 0; // 生产者索引 (Write)
static volatile uint32_t tail = 0; // 消费者索引 (Read)

bool event_post(eda_signal_t sig, void *param)
{
    ENTER_CRITICAL();

    uint32_t next = (head + 1) % EVENT_QUEUE_SIZE;
    if(next == tail)
    {
        EXIT_CRITICAL();
        return false;
    }

    event_buffer[head].signal = sig;
    event_buffer[head].param  = param;

    head = next;
    EXIT_CRITICAL();

    return true;
}

bool evene_get(eda_event_t* event)
{
    ENTER_CRITICAL();

    if(head == tail)
    {
        EXIT_CRITICAL();
        return false;
    }

    event->signal = event_buffer[tail].signal;
    event->param  = event_buffer[tail].param;

    tail = (tail + 1) % EVENT_QUEUE_SIZE;

    EXIT_CRITICAL();
    return true;
}