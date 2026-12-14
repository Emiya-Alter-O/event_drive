//utf-8
#include "eda_event.h"
#include <stddef.h>

// 定义最大缓存事件数量 (根据系统复杂度调整)
#define EVENT_QUEUE_SIZE 32

_Static_assert((EVENT_QUEUE_SIZE & (EVENT_QUEUE_SIZE - 1u)) == 0u,
               "EVENT_QUEUE_SIZE must be a power of two");

// 静态分配队列空间
static eda_event_t event_buffer[EVENT_QUEUE_SIZE];
static volatile uint32_t head = 0; // 生产者索引 (Write)
static volatile uint32_t tail = 0; // 消费者索引 (Read)
static volatile uint32_t drop_count = 0u;
static volatile bool pending = false;

bool event_post(eda_signal_t sig, void *param)
{
    uint32_t x = ENTER_CRITICAL();

    uint32_t next = (head + 1) & (EVENT_QUEUE_SIZE - 1u);
    if(next == tail)
    {
        drop_count++;
        EXIT_CRITICAL(x);
        return false;
    }

    event_buffer[head].signal = sig;
    event_buffer[head].param  = param;

    head = next;
    pending = true;
    EXIT_CRITICAL(x);

    return true;
}

bool event_get(eda_event_t* event)
{
    if(event == NULL)
    {
        return false;
    }

    uint32_t x = ENTER_CRITICAL();

    if(head == tail)
    {
        pending = false; 
        EXIT_CRITICAL(x);
        return false;
    }

    event->signal = event_buffer[tail].signal;
    event->param  = event_buffer[tail].param;

    tail = (tail + 1) & (EVENT_QUEUE_SIZE - 1u);

    if (head == tail)
    {
        pending = false;
    }

    EXIT_CRITICAL(x);
    return true;
}

bool event_pending(void)
{
    return pending;
}

uint32_t event_dropped(void)
{
    return drop_count;
}