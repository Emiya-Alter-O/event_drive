//utf-8
#include "eda_core.h"

#define EDA_EVENT_BATCH 8u

#define EDA_CPU_WINDOW_TICKS 1000u

static uint32_t win_start = 0u;
static uint32_t win_idle  = 0u;
static uint32_t win_len   = EDA_CPU_WINDOW_TICKS;
static uint32_t cpu_usage = 0u;
static bool     cpu_ready = false;


//默认空闲函数
__attribute__((weak)) void eda_idle(void)
{
    //__WFI();
}

void eda_cpu_init(uint32_t window_ticks)
{
    if (window_ticks == 0u)
    {
        return;
    }

    win_len   = window_ticks;
    win_start = softtimer_get_tick();
    win_idle  = 0u;
    cpu_usage = 0u;
    cpu_ready = true;
}

uint32_t eda_cpu_usage(void)
{
    return cpu_usage;
}

static void cpu_window_update(uint32_t now)
{
    if (!cpu_ready)
    {
        return;
    }

    const uint32_t elapsed = now - win_start;
    if (elapsed < win_len)
    {
        return;
    }

    uint32_t idle = win_idle;
    if (idle > elapsed) 
    {
        idle = elapsed;
    }

    cpu_usage = ((elapsed - idle) * 100u) / elapsed;

    win_idle  = 0u;
    win_start = now;
}

static void eda_wait_event(void)
{
    const uint32_t t0 = softtimer_get_tick();

    while (!event_pending() && (softtimer_get_tick() == t0))
    {
        eda_idle();
    }

    win_idle += (softtimer_get_tick() - t0);
}

void eda_step(void)
{
    eda_event_t event;
    uint32_t    budget = EDA_EVENT_BATCH;

    cpu_window_update(softtimer_get_tick());

    softtimer_update();
    eda_device_poll_all();

    while (budget > 0u && event_get(&event))
    {
        eda_bus_dispatch(&event);
        budget--;
    }

    if (budget > 0u)
    {
        eda_wait_event();
    }
}


void eda_init(void)
{
    // softtimer_init(HAL_GetTick); //根据实际传入参数
    eda_bus_init();
    eda_device_registry_init(); 

    eda_cpu_init(EDA_CPU_WINDOW_TICKS);
}

void eda_run(void)
{
    while(1)
    {
        eda_step();
    }
}