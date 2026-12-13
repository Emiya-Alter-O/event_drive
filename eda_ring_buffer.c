//utf-8
#include "eda_ring_buffer.h"
#include <string.h>

static inline int is_power_of_two(uint32_t v)
{
    return (v != 0u) && ((v & (v - 1u)) == 0u);
}

int ring_buffer_init(ring_buffer_handle_t rb, uint8_t* pool, uint32_t size)
{
    if((rb == NULL) || (pool == NULL) || !is_power_of_two(size))
    {
        return -1;
    }
    rb->buffer = pool;
    rb->size   = size;
    rb->mask   = size-1;
    rb->head   = 0;
    rb->tail   = 0;

    return 0;
}

static inline uint32_t ring_buffer_count(ring_buffer_handle_t rb)
{
    return (rb->head - rb->tail);   
}

uint32_t ring_buffer_write(ring_buffer_handle_t rb, const uint8_t *data, uint32_t len)
{
    if(rb == NULL || data == NULL || len == 0u)
    {
        return 0u;
    }

    uint32_t free = rb->size - ring_buffer_count(rb);

    if(len > free)
    {
        len = free;
    }

    uint32_t start = rb->head & rb->mask;
    uint32_t first = rb->size - start;
    if (first > len) 
    {
        first = len;
    }

    memcpy(&rb->buffer[start], data, first);

    if (len > first)
    {
        memcpy(&rb->buffer[0], data + first, len - first);
    }

    rb->head += len;

    return len;
}

uint32_t ring_buffer_read(ring_buffer_handle_t rb, uint8_t *data, uint32_t len)
{
    if(rb == NULL || data == NULL || len == 0u)
    {
        return 0u;
    }

    uint32_t count = ring_buffer_count(rb);

    if(len > count)
    {
        len = count;
    }

    uint32_t start = rb->tail & rb->mask;
    uint32_t first = rb->size - start;

    if(first > len)
    {
        first = len;
    }
    memcpy(data, &rb->buffer[start], first);

    if(len > first)
    {
        memcpy(data + first, &rb->buffer[0], len - first);
    }

    rb->tail += len;
    return len;
}