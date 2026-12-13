//UTF-8
//侵入式链表组件
#ifndef EDA_LIST_H
#define EDA_LIST_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h> // for offsetof

#ifdef __cplusplus
extern "C" {
#endif

//定义双向链表节点结构体，它只包含前后指针，不包含任何数据
typedef struct eda_list_node 
{
    struct eda_list_node *next;
    struct eda_list_node *prev;
} eda_list_node_t;

//定义双向链表结构体，它包含一个头节点，头节点不存储数据，只是作为链表的起点
typedef struct eda_list 
{
    eda_list_node_t head; //链表头节点
} eda_list_t;

typedef eda_list_t* list_handle_t;
typedef eda_list_node_t* list_node_handle_t;

#ifndef container_of
#define container_of(ptr, type, member) \
    ((type *)((char *)(ptr) - offsetof(type, member)))
#endif

//普通遍历
#define list_for_each(pos, head_node) \
    for (pos = (head_node)->next; pos != (head_node); pos = pos->next)

//安全遍历
#define list_for_each_safe(pos, n, head_node)     \
    for (pos = (head_node)->next, n = pos->next;  \
         pos != (head_node);                      \
         pos = n, n = pos->next)


//初始化链表，将头节点的前后指针指向自身，表示链表为空    
static inline void list_init(list_handle_t list)
{
    list->head.next = &list->head;
    list->head.prev = &list->head;
}

//在链表中添加新节点，new_node是要添加的节点，prev是新节点的前一个节点，next是新节点的后一个节点
static inline void list_add(list_node_handle_t new_node, list_node_handle_t prev, list_node_handle_t next)
{
    next->prev = new_node;
    new_node->next = next;
    new_node->prev = prev;
    prev->next = new_node;
}

//在链表头部添加新节点，list是链表，new_node是要添加的节点
static inline void list_add_head(list_handle_t list, list_node_handle_t new_node)
{
    list_add(new_node, &list->head, list->head.next);
}

//在链表尾部添加新节点，list是链表，new_node是要添加的节点
static inline void list_add_tail(list_handle_t list, list_node_handle_t new_node)
{
    list_add(new_node, list->head.prev, &list->head);
}

//从链表中删除节点，node是要删除的节点
static inline void list_del(list_node_handle_t node)
{
    if (node->next != NULL && node->prev != NULL)
    {
        node->prev->next = node->next;
        node->next->prev = node->prev;
        node->next = NULL;
        node->prev = NULL;   
    }
}

//判断链表是否为空，如果链表为空，返回true，否则返回false
static inline bool list_empty(list_handle_t list)
{
    return (list->head.next == &list->head);
}


#ifdef __cplusplus
}
#endif

#endif