//utf-8
/* ------------------------------------------------------------------
 * eda_io.h - 轻量级格式化输出组件
 *
 * 设计要点：
 *   1. eda_printf() 实现类 printf 的格式化输出，不依赖 libc 的 printf
 *      家族，无动态内存分配、无全局状态，可用于裸机/RTOS 工程；
 *   2. 底层数据流输出由弱函数 eda_io_write() 打桩，默认空实现。
 *      用户在应用工程中定义同名强符号即可对接 UART/USB/RTT 等通道；
 *   3. 输出按 EDA_IO_BUF_SIZE 分块调用 eda_io_write()，减少发送次数；
 *      缓冲区位于调用栈，EDA_IO_BUF_SIZE 可在编译选项中覆盖；
 *   4. 无全局状态，但多个上下文并发调用时底层写入可能交错，
 *      需由调用上下文或 eda_io_write() 实现保证串行化。
 *
 * 支持的格式：
 *   说明符：%d %i %u %o %x %X %c %s %p %%
 *   标志  ：- 左对齐  + 正号  空格(正数留空)  0 补零  # 0x/0 前缀
 *   宽度  ：十进制数字或 *
 *   精度  ：.十进制数字或 .*（字符串最大长度 / 整数最小位数）
 *   长度  ：l（long / unsigned long）；h / hh 按提升后的 int 读取
 *   不支持：浮点（%f %e %g %a）、64 位长度（%ll）、%n、宽字符（%ls）
 *          以及 j/z/t/L 长度修饰；不支持的格式项会原样输出且不消耗参数。
 * ------------------------------------------------------------------ */
#ifndef EDA_IO_H
#define EDA_IO_H

#include <stdint.h>

/* 底层输出分块缓冲大小（字节） */
#ifndef EDA_IO_BUF_SIZE
#define EDA_IO_BUF_SIZE 32u
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* 底层数据流输出（弱符号打桩）
 * data/len: 待输出数据及字节数，数据不保证以 '\0' 结尾。
 * 默认实现为空；用户定义同名强符号时以用户实现为准。
 * 注意：实现中不得修改 data 指向的内容。 */
void eda_io_write(const char *data, uint32_t len);

/* 格式化输出，返回实际输出的字符数；fmt 为 NULL 时返回 0。
 * 支持的格式见文件头说明；不支持的格式项原样输出。 */
#if defined(__GNUC__)
__attribute__((format(printf, 1, 2)))
#endif
int eda_printf(const char *fmt, ...);

#ifdef __cplusplus
}
#endif

#endif /* EDA_IO_H */
