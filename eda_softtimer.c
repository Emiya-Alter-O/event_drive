//utf-8
#include "eda_softtimer.h"

static eda_list_t active_timers;    //定时器链表

//初始化定时器链表
void softtimer_init(void)
{
    list_init(&active_timers);
}

//获取系统tick
uint32_t softtimer_get_tick(void)
{
    return  HAL_GetTick();  //根据实际api进行修改
}

//设置定时器参数
uint32_t softtimer_set(softtimer_handle_t timer, uint32_t time, uint32_t cnt, softtimer_callback_t cb, void* ctx)
{
    if(timer == NULL)
    {
        return;
    }

    timer->time       = time;
    timer->cnt        = cnt;
    timer->callback   = cb;
    timer->context    = ctx;
    timer->is_running = false;

    if(cnt)
    {
        timer->is_periodic = false;
    }
    else
    {
        timer->is_periodic = true;
    }
}

//停止定时器
void softtimer_stop(softtimer_handle_t timer)
{
    if(timer == NULL)
    {
        return;
    }

    ENTER_CRITICAL();

    if(timer->is_running)
    {
        list_del(&timer->node);
        timer->is_running = false;
    }

    EXIT_CRITICAL();
}

//启动定时器
void softtimer_start(softtimer_handle_t timer)
{
    if(timer == NULL || timer->callback == NULL)
    {
        return;
    }

    ENTER_CRITICAL();

    if(timer->is_running)
    {
        list_del(&timer->node);
    }

    timer->timeout    = softtimer_get_tick + timer->time;
    timer->is_running = true;

    list_add_tail(&active_timers, &timer->node);

    EXIT_CRITICAL();
}

void softtimer_update(void)
{
    uint32_t current_tick = softtimer_get_tick();
    list_node_handle_t pos next;
    softtimer_handle_t timer;

    for(pos = active_timers.head.next, next = pos->next;
        pos != &active_timers.head;
        pos = next, next = pos->next)

        timer = container_of(pos, eda_softtimer_t, node);
        
        if(current_tick >= timer->timeout)
        {
            if(timer->callback)
            {
                ENTER_CRITICAL();
                timer->callback(timer->context);
                EXIT_CRITICAL();
            }
        }

        if(timer->is_periodic)
        {
            ENTER_CRITICAL();
            timer->timeout += timer->time;
            EXIT_CRITICAL();
        }
        else
        {
            if(timer->cnt)
            {
                ENTER_CRITICAL();
                timer->cnt--;
                timer->timeout += timer->time;
                EXIT_CRITICAL();
            }
            else 
            {
                softtimer_stop(timer);
            }
        }
}
