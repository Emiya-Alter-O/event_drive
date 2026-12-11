//utf-8
#include "eda_bus.h"

static eda_list_t subscriber_list;
static bool is_init = false;

void eda_bus_init(void)
{
    if(!is_init)
    {
        list_init(&subscriber_list);
        is_init = true;
    }
}

void eda_bus_subscribe(eda_subscriber_t *sub, uint16_t sig, eda_bus_callback callback)
{
    if(!is_init) 
    {
        return;
    }

    sub->sig = sig;
    sub->callback = callback;

    list_add_tail(&subscriber_list, &sub->node);
}

void eda_bus_dispatch(eda_event_t const*event)
{
    if(!is_init) 
    {
        return;
    }

    eda_subscriber_t* sub;
    list_node_handle_t pos;

    list_for_each(pos, &subscriber_list.head)
    {
        sub = container_of(pos, eda_subscriber_t, node);

        if(sub->sig == event->signal || sub->sig == 0XFFFF)
        {
            if(sub->callback)
            {
                sub->callback(event);
            }
        }
    }
}