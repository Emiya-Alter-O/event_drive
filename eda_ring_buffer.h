//utf-8
//环形缓冲区组件
#ifndef EDA_RING_BUFFER_H
#define EDA_RING_BUFFER_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct eda_ring_buffer 
{
    uint8_t *buffer;      //缓冲区指针（由外部传入，避免内部 malloc）
    uint32_t size;         //缓冲区大小
    uint32_t mask;         //缓冲区大小
    volatile uint32_t head;         //头指针索引
    volatile uint32_t tail;         //尾指针索引
} eda_ring_buffer_t;

typedef eda_ring_buffer_t* ring_buffer_handle_t;

int ring_buffer_init(ring_buffer_handle_t rb, uint8_t* pool, uint32_t size);
uint32_t ring_buffer_write(ring_buffer_handle_t rb, const uint8_t *data, uint32_t len);
uint32_t ring_buffer_read(ring_buffer_handle_t rb, uint8_t *data, uint32_t len);


#ifdef __cplusplus
}
#endif

#endif