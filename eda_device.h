//utf-8
/* ------------------------------------------------------------------
 * eda_device.h - 设备基类（面向对象的“基类 + 虚表 + 注册表”）
 *
 * 设计要点：
 *   1. 所有设备类（uart / spi / adc ...）都继承 eda_device_t，
 *      用 container_of 从基类指针反推子类指针；
 *   2. 行为通过 const 虚表 eda_device_ops_t 分发，全类共享一份，
 *      每个实例只多一个指针（8 字节），而不是每个实例存一堆函数指针；
 *   3. 对外统一 open/close/read/write/ioctl/poll，上层代码只依赖基类，
 *      换驱动、加设备都不需要改调用方；
 *   4. 设备名可用于 eda_device_find("uart1")，为后续配置表/命令行保留入口。
 * ------------------------------------------------------------------ */
#ifndef EDA_DEVICE_H
#define EDA_DEVICE_H

#include <stdint.h>
#include <stdbool.h>

#include "eda_list.h"
#include "eda_event.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 统一错误码：read/write 返回“字节数(>=0) 或负错误码” */
#define EDA_OK          0
#define EDA_ERR        (-1)
#define EDA_ERR_PARAM  (-2)
#define EDA_ERR_STATE  (-3)
#define EDA_ERR_BUSY   (-4)
#define EDA_ERR_NOENT  (-5)

typedef enum
{
    EDA_DEV_CLOSED = 0,   // 未打开
    EDA_DEV_OPENED,       // 已打开
} eda_dev_state_t;

typedef struct eda_device eda_device_t;

/* 虚表：子类只实现自己关心的项，其余置 NULL */
typedef struct eda_device_ops
{
    const char *cls;                                        // 类名，便于调试
    int  (*open)(eda_device_t *self);
    int  (*close)(eda_device_t *self);
    int  (*read)(eda_device_t *self, void *buf, uint32_t len);
    int  (*write)(eda_device_t *self, const void *buf, uint32_t len);
    int  (*ioctl)(eda_device_t *self, uint32_t cmd, void *arg);
    void (*poll)(eda_device_t *self);                       // 事件兜底泵，主循环轮询点
} eda_device_ops_t;

struct eda_device
{
    eda_list_node_t         node;    // 全局设备链表节点
    const eda_device_ops_t *ops;     // 虚表指针（const，类级共享）
    const char             *name;    // 设备名，如 "uart1"
    eda_signal_t            sig;     // 就绪时投递的信号
    eda_dev_state_t         state;   // 打开状态
};

/* register 用 node.next == NULL 判断"未注册"，所以设备对象必须零初始化。
 * 用这个宏初始化子类的 dev 成员，node 一定是 (NULL, NULL)，
 *       避免栈上/动态分配的随机值被误判为"已注册"。 */
#define EDA_DEVICE_INIT(ops_, name_, sig_)      \
    { .node  = { NULL, NULL },                  \
      .ops   = (ops_),                          \
      .name  = (name_),                         \
      .sig   = (sig_),                          \
      .state = EDA_DEV_CLOSED }

/* 用法（子类）：
 * static uart_dev_t g_uart1 = {
 *     .dev  = EDA_DEVICE_INIT(&uart_ops, "uart1", SIG_UART_DATA),
 *     .base = USART1,
 * }; */

/* ---------------- 注册表 ----------------
 * 上下文约定：
 *   - register / unregister：仅限初始化阶段或主循环上下文；
 *     轮询进行中调用会返回 EDA_ERR_BUSY。
 *   - find：主循环上下文；不要和 unregister 并发。
 *   - notify：可 ISR 调用（内部走 event_post，自带临界区）。
 *   - 不要在 ISR 里 register/unregister：遍历方不持锁，链表会被撕裂。
 */
void          eda_device_registry_init(void);
int           eda_device_register(eda_device_t *dev);
int           eda_device_unregister(eda_device_t *dev);
eda_device_t *eda_device_find(const char *name);
void          eda_device_poll_all(void);

/* 可 ISR 调用：投递 dev->sig，param 为基类指针 
 * 返回 false 表示队列满（通知被丢弃）或设备未配置信号。 */
bool          eda_device_notify(eda_device_t *dev);

/* ---------------- 多态调用入口（空指针安全） ---------------- */
int eda_device_open(eda_device_t *dev);
int eda_device_close(eda_device_t *dev);
int eda_device_read(eda_device_t *dev, void *buf, uint32_t len);
int eda_device_write(eda_device_t *dev, const void *buf, uint32_t len);
int eda_device_ioctl(eda_device_t *dev, uint32_t cmd, void *arg);

/* 向下转型：由基类指针取得子类指针（C 里的 dynamic_cast） */
#define EDA_DEV_TO(type, devptr) container_of((devptr), type, dev)

#ifdef __cplusplus
}
#endif

#endif /* EDA_DEVICE_H */
