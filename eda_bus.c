//utf-8
#include "eda_bus.h"

#define EDA_SIG_ANY 0xFFFFu

static eda_list_t subscriber_list;
static bool is_init = false;
static volatile bool in_dispatch = false;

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

    if (sub == NULL || callback == NULL || sub->node.next != NULL || in_dispatch)
    {
        return;
    }

    sub->sig = sig;
    sub->callback = callback;

    list_add_tail(&subscriber_list, &sub->node);
}

void eda_bus_unsubscribe(eda_subscriber_t *sub)
{
    if (sub == NULL || sub->node.next == NULL || in_dispatch)
    {
        return;
    }
    list_del(&sub->node);
}

void eda_bus_dispatch(eda_event_t const*event)
{
    if (in_dispatch)
    {
        return;
    }

    if(!is_init || event == NULL) 
    {
        return;
    }

    eda_subscriber_t* sub;
    list_node_handle_t pos, next;

    in_dispatch = true;
    list_for_each_safe(pos, next, &subscriber_list.head)
    {
        sub = container_of(pos, eda_subscriber_t, node);

        if(sub->sig == (uint16_t)event->signal || sub->sig == EDA_SIG_ANY)
        {
            if(sub->callback)
            {
                sub->callback(event);
            }
        }
    }
    in_dispatch = false;
}