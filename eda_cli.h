//utf-8
/* ------------------------------------------------------------------
 * eda_cli.h - 适用于 MCU 的命令行解释器
 *
 * 设计要点：
 *   1. 静态内存、无动态分配、无 libc 输入输出依赖；行缓冲、参数表、
 *      历史记录全部在编译期确定大小，可通过宏裁剪；
 *   2. 外部依赖以弱函数给出默认打桩，应用工程定义同名强符号即可对接：
 *        - eda_cli_write()：终端输出，默认转发到 eda_io_write()
 *        - eda_cli_read() ：终端非阻塞批量读，默认无数据
 *   3. 主循环调用 eda_cli_poll() 驱动：单次 poll 通过 eda_cli_read()
 *      批量拉取最多 EDA_CLI_RX_BUDGET 字节，再逐字节处理行编辑、解析并
 *      执行命令。输入可由 UART 接收中断写入环形缓冲，eda_cli_read()
 *      一次从环形缓冲取出整批字节，避免逐字节函数调用开销；
 *   4. 行编辑：回显、退格、Ctrl+U 清行、Ctrl+C 取消、Tab 命令补全、
 *      上下键历史记录；
 *   5. 解析：空白分隔参数，支持双引号包裹含空格的参数及 \" \\ 转义，
 *      默认最多 EDA_CLI_MAX_ARGS 个参数（含命令名）；
 *   6. 命令表由用户以静态数组提供（CLI 只保存指针不拷贝），
 *      命令处理函数返回 0 表示成功，非 0 时解释器追加一行错误提示；
 *      内置 help 命令列出命令表，用户命令表中同名 "help" 优先；
 *   7. 单实例（全局静态上下文），eda_cli_poll()/eda_cli_exec() 不可重入。
 *
 * 命令处理函数输出：可用 eda_cli_puts()/eda_cli_putc()，
 * 或使用 eda_io.h 的 eda_printf()（默认两者走同一输出通道）。
 *
 * 配置宏（可在编译选项或包含本头文件前覆盖）：
 *   EDA_CLI_LINE_SIZE      单行最大字符数（含结尾 '\0'），默认 96
 *   EDA_CLI_MAX_ARGS       单条命令最大参数个数（含命令名），默认 8
 *   EDA_CLI_HISTORY_SIZE   历史记录条数，0 关闭历史，默认 4
 *   EDA_CLI_RX_BUDGET      每次 poll 最多处理的输入字节数（默认 32，
 *                          同时决定 poll 内批量读取缓冲的字节数）
 *   EDA_CLI_PROMPT         默认提示符字符串，默认 "eda> "
 * ------------------------------------------------------------------ */
#ifndef EDA_CLI_H
#define EDA_CLI_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef EDA_CLI_LINE_SIZE
#define EDA_CLI_LINE_SIZE 96u
#endif

#ifndef EDA_CLI_MAX_ARGS
#define EDA_CLI_MAX_ARGS 8u
#endif

#ifndef EDA_CLI_HISTORY_SIZE
#define EDA_CLI_HISTORY_SIZE 4u
#endif

#ifndef EDA_CLI_RX_BUDGET
#define EDA_CLI_RX_BUDGET 32u
#endif

#ifndef EDA_CLI_PROMPT
#define EDA_CLI_PROMPT "eda> "
#endif

/* 执行结果 / 错误码：>= 0 为命令处理函数返回值，< 0 为解释器错误 */
#define EDA_CLI_OK           0
#define EDA_CLI_ERR_ARG    (-1)   /* 参数错误 / 参数过多 / 命令不存在 */
#define EDA_CLI_ERR_FAIL   (-2)   /* 命令执行失败 */
#define EDA_CLI_ERR_SYNTAX (-3)   /* 语法错误：引号未闭合 */

typedef int (*eda_cli_cmd_fn)(int argc, char *argv[]);

typedef struct eda_cli_command
{
    const char      *name;      /* 命令名，不能为 NULL */
    const char      *help;      /* 帮助说明，可为 NULL */
    eda_cli_cmd_fn   handler;   /* 处理函数，参数 argv[0] 为命令名 */
} eda_cli_command_t;

/* 静态命令表项初始化 */
#define EDA_CLI_CMD(name_, help_, fn_) { (name_), (help_), (fn_) }

/* ---------------- 弱接口（应用工程定义同名强符号覆盖） ---------------- */

/* 终端输出：默认转发到 eda_io_write()，用户可直接实现 eda_io_write()
 * 或覆盖本函数以将 CLI 输出独立路由到指定通道。
 * 注意：实现中不得修改 data 指向的内容，数据不保证以 '\0' 结尾。 */
void eda_cli_write(const char *data, uint32_t len);

/* 终端非阻塞批量读：从输入源读取最多 max_len 字节到 buf，返回实际读到
 * 的字节数（无数据返回 0；允许少于 max_len，下一次 poll 会继续取）。
 * 默认实现恒返回 0。典型实现（UART 接收中断写入环形缓冲，主循环取出）：
 *     uint32_t eda_cli_read(uint8_t *buf, uint32_t max_len)
 *     {
 *         return ring_buffer_read(&g_uart_rx_rb, buf, max_len);
 *     }
 * 该实现一次调用即可取出整批待处理字节；poll 每次最多调用读取直到
 * 返回 0 或 EDA_CLI_RX_BUDGET 耗尽。实现不得阻塞。 */
uint32_t eda_cli_read(uint8_t *buf, uint32_t max_len);

/* ---------------- 解释器接口 ---------------- */

/* 初始化解释器并绑定命令表（只保存 cmds 指针，表须保持常驻）。
 * cmds 为 NULL 或 count 为 0 时仅内置 help 可用。 */
void eda_cli_init(const eda_cli_command_t *cmds, uint16_t count);

/* 主循环轮询：首次调用输出提示符，随后最多处理 EDA_CLI_RX_BUDGET
 * 个输入字节（行编辑、回车执行命令、执行后输出提示符）。 */
void eda_cli_poll(void);

/* 执行一条命令（程序化调用，不经过行编辑和回显）。line 可为常量串；
 * 返回命令处理函数返回值，或 EDA_CLI_ERR_* 错误码。
 * 内部使用 EDA_CLI_LINE_SIZE 字节栈缓冲，超长返回 EDA_CLI_ERR_ARG。 */
int eda_cli_exec(const char *line);

/* 设置提示符（只保存指针，字符串须常驻）；prompt 为 NULL 时用默认值 */
void eda_cli_set_prompt(const char *prompt);

/* 开/关输入回显（默认开）；关闭不影响提示符与命令输出 */
void eda_cli_set_echo(bool enable);

/* 立即输出当前提示符 */
void eda_cli_prompt(void);

/* ---------------- 命令处理函数辅助接口 ---------------- */

/* 输出字符串 / 单字符（走 eda_cli_write 弱接口） */
void eda_cli_puts(const char *str);
void eda_cli_putc(char ch);

/* 解析十进制或 0x 十六进制无符号整数；可带前导 '+'。
 * 成功写入 *out 返回 true；空串、非法字符、溢出返回 false。 */
bool eda_cli_parse_u32(const char *str, uint32_t *out);

/* 解析十进制或 0x 十六进制有符号整数；可带前导 '+'/'-'，
 * 十六进制按数值大小处理（如 -0x10 表示 -16）。
 * 范围 [INT32_MIN, INT32_MAX]；失败返回 false。 */
bool eda_cli_parse_i32(const char *str, int32_t *out);

#ifdef __cplusplus
}
#endif

#endif /* EDA_CLI_H */
