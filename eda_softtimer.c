//utf-8
#include "eda_softtimer.h"

#define EDA_TIMER_MAX_BURST 8u    //最大允许的定时器回调连续执行次数，防止长时间阻塞系统

static uint32_t default_get_tick(void);

static eda_list_t active_timers;    //定时器链表
static softtimer_tick_fn s_get_tick = default_get_tick;

//初始化定时器链表
void softtimer_init(softtimer_tick_fn get_tick)
{
    list_init(&active_timers);
    if (get_tick != NULL)
    {
        s_get_tick = get_tick;
    } 
}

//获取系统tick
static uint32_t default_get_tick(void)
{
    return 0; 
    //return  HAL_GetTick();  //根据实际api进行修改
}

uint32_t softtimer_get_tick(void)
{
    return (s_get_tick != NULL) ? s_get_tick() : 0u;
}

//设置定时器参数
void softtimer_set(softtimer_handle_t timer, uint32_t time, uint32_t cnt, softtimer_callback_t cb, void* ctx)
{
    if(timer == NULL || time == 0u)
    {
        return;
    }

    timer->time       = time;
    timer->cnt        = cnt;
    timer->cnt_init   = cnt;
    timer->callback   = cb;
    timer->context    = ctx;
    timer->is_running = false;
    timer->is_periodic = (cnt == 0u);
}

//停止定时器
void softtimer_stop(softtimer_handle_t timer)
{
    if(timer == NULL)
    {
        return;
    }

    uint32_t x = ENTER_CRITICAL();

    if(timer->is_running)
    {
        list_del(&timer->node);
        timer->is_running = false;
    }

    EXIT_CRITICAL(x);
}

//启动定时器
void softtimer_start(softtimer_handle_t timer)
{
    if(timer == NULL || timer->callback == NULL || timer->time == 0)
    {
        return;
    }

    uint32_t x = ENTER_CRITICAL();

    if(timer->is_running)
    {
        list_del(&timer->node);
    }

    timer->timeout    = softtimer_get_tick() + timer->time;
    timer->is_running = true;

    list_add_tail(&active_timers, &timer->node);

    EXIT_CRITICAL(x);
}

void softtimer_restart(softtimer_handle_t timer)
{
    if (timer == NULL || timer->callback == NULL || timer->time == 0u)
    {
        return;
    }

    uint32_t x = ENTER_CRITICAL();
    {
        if (timer->is_running)
        {
            list_del(&timer->node);
        }

        timer->cnt        = timer->cnt_init;
        timer->timeout    = softtimer_get_tick() + timer->time;
        timer->is_running = true;

        list_add_tail(&active_timers, &timer->node);
    }
    EXIT_CRITICAL(x);
}

static inline bool timer_expired(uint32_t now, uint32_t deadline)
{
    return (int32_t)(now - deadline) >= 0;
}

void softtimer_update(void)
{
    uint32_t current_tick = softtimer_get_tick();
    list_node_handle_t pos, next;
    softtimer_handle_t timer;

    for(pos = active_timers.head.next, next = pos->next;
        pos != &active_timers.head;
        pos = next, next = pos->next)
        {
            timer = container_of(pos, eda_softtimer_t, node);
            
            if(!timer_expired(current_tick, timer->timeout))
            {
                continue;
            }

            if(timer->is_periodic)
            {
                uint32_t missed = (current_tick - timer->timeout) / timer->time + 1u;  //计算错过的周期数
                uint32_t burst  = (missed > EDA_TIMER_MAX_BURST) ? EDA_TIMER_MAX_BURST : missed;

                timer->timeout += missed * timer->time;  //更新下一个超时时间

                if (timer->callback)
                {
                    for (uint32_t i = 0; i < burst && timer->is_running; i++)
                    {
                        timer->callback(timer->context);
                    }
                }

                continue;  //继续检查下一个定时器
            }
            else
            {
                if(timer->cnt > 1u)
                {
                    timer->cnt--;
                    timer->timeout += timer->time;
                }
                else 
                {
                    softtimer_stop(timer);
                    continue;
                }
            }

            if(timer->callback)
            {
                timer->callback(timer->context);
            }
        }
}
