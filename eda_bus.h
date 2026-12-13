//utf-8
#ifndef EDA_BUS_H
#define EDA_BUS_H

#include "eda_event.h"
#include "eda_list.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void(*eda_bus_callback)(eda_event_t const*event);

typedef struct
{
    eda_list_node_t node;          // 链表节点
    uint16_t sig;              
    eda_bus_callback callback;     // 回调函数
}eda_subscriber_t;

void eda_bus_init(void);
void eda_bus_subscribe(eda_subscriber_t *sub, uint16_t sig, eda_bus_callback callback);
void eda_bus_unsubscribe(eda_subscriber_t *sub);
void eda_bus_dispatch(eda_event_t const*event);

#ifdef __cplusplus
}
#endif

#endif