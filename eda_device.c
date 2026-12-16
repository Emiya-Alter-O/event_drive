//utf-8
#include "eda_device.h"

#include <stddef.h>
#include <string.h>

static eda_list_t s_devices;
static bool       s_ready = false;
static volatile bool s_in_poll = false;   /* 轮询进行中：禁止增删设备 */

void eda_device_registry_init(void)
{
    if (!s_ready)
    {
        list_init(&s_devices);
        s_ready = true;
    }
}

int eda_device_register(eda_device_t *dev)
{
    if (dev == NULL || dev->ops == NULL)
    {
        return EDA_ERR_PARAM;
    }

    if (s_in_poll)
    {
        return EDA_ERR_BUSY;   /* 轮询中改表会破坏遍历 */
    }

    /* 没有信号就没法 notify，属于配置错误，早退早发现 */
    if (dev->sig == SIG_IDLE)
    {
        return EDA_ERR_PARAM;
    }

    if (dev->node.next != NULL) 
    {
        return EDA_ERR_BUSY;
    }

    eda_device_registry_init(); 

    list_add_tail(&s_devices, &dev->node);
    return EDA_OK;
}

int eda_device_unregister(eda_device_t *dev)
{
    if (dev == NULL || dev->node.next == NULL)
    {
        return EDA_ERR_PARAM;
    }

    if (s_in_poll)
    {
        return EDA_ERR_BUSY;
    }

    /* 已打开的设备必须先关：否则时钟、NVIC 中断、引脚复用都留在开启状态，
     * 摘链后没人再管它，属于泄漏式残留。 */
    if (dev->state == EDA_DEV_OPENED)
    {
        (void)eda_device_close(dev);
    }

    list_del(&dev->node);
    return EDA_OK;
}

eda_device_t *eda_device_find(const char *name)
{
    if (name == NULL || !s_ready)
    {
        return NULL;
    }

    list_node_handle_t pos, next;
    list_for_each_safe(pos, next, &s_devices.head)
    {
        eda_device_t *dev = container_of(pos, eda_device_t, node);
        if (dev->name != NULL && strcmp(dev->name, name) == 0)
        {
            return dev;
        }
    }

    return NULL;
}

void eda_device_poll_all(void)
{
    if (!s_ready)
    {
        return;
    }

    list_node_handle_t pos, next;
    /* 置位后，poll 回调里调 unregister 会被拒绝，遍历不会踩到已摘除的节点；
     * 用 safe 版遍历作为第二道保险（回调仍可能摘别的节点）。 */
    s_in_poll = true;
    list_for_each_safe(pos, next, &s_devices.head)
    {
        eda_device_t *dev = container_of(pos, eda_device_t, node);
        if (dev->ops != NULL && dev->ops->poll != NULL)
        {
            dev->ops->poll(dev);
        }
    }
    s_in_poll = false;
}

bool eda_device_notify(eda_device_t *dev)
{
    /* sig 默认是 SIG_IDLE(0)：投出去也没人订阅，直接判掉，别伪装成"已通知" */
    if (dev == NULL || dev->sig == SIG_IDLE)
    {
        return false;
    }

    /* 队列满时返回 false，交给调用方决定重试还是计数 */
    return event_post(dev->sig, dev);
}

int eda_device_open(eda_device_t *dev)
{
    if (dev == NULL || dev->ops == NULL)
    {
        return EDA_ERR_PARAM;
    }

    /* 已打开就不再下发，避免外设被重复初始化（重复使能时钟/中断） */
    if (dev->state == EDA_DEV_OPENED)
    {
        return EDA_ERR_STATE;
    }

    if (dev->ops->open == NULL)
    {
        return EDA_ERR_STATE;
    }

    int ret = dev->ops->open(dev);
    if (ret == EDA_OK)
    {
        dev->state = EDA_DEV_OPENED;   /* 成功才置位：失败时保持 CLOSED */
    }
    return ret;
}

int eda_device_close(eda_device_t *dev)
{
    if (dev == NULL || dev->ops == NULL)
    {
        return EDA_ERR_PARAM;
    }

    if (dev->state != EDA_DEV_OPENED)
    {
        return EDA_ERR_STATE;          /* 未打开就别往下发 */
    }

    if (dev->ops->close == NULL)
    {
        return EDA_ERR_STATE;
    }

    int ret = dev->ops->close(dev);
    if (ret == EDA_OK)
    {
        dev->state = EDA_DEV_CLOSED;
    }
    return ret;
}

int eda_device_read(eda_device_t *dev, void *buf, uint32_t len)
{
    if (dev == NULL || buf == NULL || len == 0u ||
        dev->ops == NULL || dev->ops->read == NULL)
    {
        return EDA_ERR_PARAM;
    }

    return dev->ops->read(dev, buf, len);
}

int eda_device_write(eda_device_t *dev, const void *buf, uint32_t len)
{
    if (dev == NULL || buf == NULL || len == 0u ||
        dev->ops == NULL || dev->ops->write == NULL)
    {
        return EDA_ERR_PARAM;
    }

    return dev->ops->write(dev, buf, len);
}

int eda_device_ioctl(eda_device_t *dev, uint32_t cmd, void *arg)
{
    if (dev == NULL || dev->ops == NULL || dev->ops->ioctl == NULL)
    {
        return EDA_ERR_PARAM;
    }

    return dev->ops->ioctl(dev, cmd, arg);
}
