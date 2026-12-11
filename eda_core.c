//utf-8
#include "eda_core.h"

//默认空闲函数
__attribute__((weak)) void eda_idle(void)
{
    //__WFI();
}

void eda_init(void)
{
    softtimer_init();
    eda_bus_init();
}

void eda_run(void)
{
    eda_event_t event;

    while(1)
    {
        softtimer_update();

        if(event_get(&event))
        {
            eda_bus_dispatch(&event);
        }
        else
        {
            eda_idle();
        }
    }
}