//utf-8
#include "eda_cli.h"
#include "eda_io.h"

#include <stddef.h>
#include <string.h>

#define CLI_ESC_NONE  0u
#define CLI_ESC_START 1u
#define CLI_ESC_CSI   2u

_Static_assert(EDA_CLI_LINE_SIZE >= 8u, "EDA_CLI_LINE_SIZE too small");
_Static_assert(EDA_CLI_MAX_ARGS >= 1u, "EDA_CLI_MAX_ARGS must be >= 1");
_Static_assert(EDA_CLI_RX_BUDGET >= 1u, "EDA_CLI_RX_BUDGET must be >= 1");
#if EDA_CLI_HISTORY_SIZE > 0
_Static_assert(EDA_CLI_HISTORY_SIZE <= 64u, "EDA_CLI_HISTORY_SIZE too large");
#endif

typedef struct
{
    const eda_cli_command_t *cmds;       // 用户命令表（不拷贝）
    uint16_t cmd_count;                  // 命令表项数
    const char *prompt;                  // 提示符，NULL 用 EDA_CLI_PROMPT
    bool active;                         // 是否已初始化
    bool started;                        // 是否已输出过首次提示符
    bool echo;                           // 输入回显开关
    bool last_cr;                        // 上一字符为 '\r'，用于吞掉 "\r\n" 中的 '\n'
    uint8_t esc_state;                   // ANSI 转义序列解析状态
    char line[EDA_CLI_LINE_SIZE];        // 当前行缓冲（同时用于原地切分参数）
    uint16_t len;                        // 当前行有效字符数（不含结尾 '\0'）
    int16_t hist_pos;                    // 历史浏览位置：0 为最新，-1 表示未浏览
#if EDA_CLI_HISTORY_SIZE > 0
    char history[EDA_CLI_HISTORY_SIZE][EDA_CLI_LINE_SIZE];
    uint8_t hist_count;                  // 已记录条数
    uint8_t hist_head;                   // 下一条写入位置
#endif
} eda_cli_t;

static eda_cli_t g_cli;

/* ---------------- 弱接口默认实现 ---------------- */

__attribute__((weak)) void eda_cli_write(const char *data, uint32_t len)
{
    if ((data != NULL) && (len > 0u))
    {
        eda_io_write(data, len);
    }
}

__attribute__((weak)) uint32_t eda_cli_read(uint8_t *buf, uint32_t max_len)
{
    (void)buf;
    (void)max_len;
    return 0u;
}

/* ---------------- 基础辅助 ---------------- */

static uint32_t cli_strlen(const char *str)
{
    uint32_t len = 0u;

    while (str[len] != '\0')
    {
        len++;
    }
    return len;
}

static bool cli_str_eq(const char *a, const char *b)
{
    while ((*a != '\0') && (*a == *b))
    {
        a++;
        b++;
    }
    return (*a == *b);
}

static bool cli_starts_with(const char *text, const char *prefix, uint32_t prefix_len)
{
    uint32_t i;

    for (i = 0u; i < prefix_len; i++)
    {
        if (text[i] != prefix[i])
        {
            return false;
        }
    }
    return true;
}

static bool cli_is_space(char ch)
{
    return (ch == ' ') || (ch == '\t');
}

static int cli_digit(char ch, uint32_t base)
{
    uint32_t d;

    if ((ch >= '0') && (ch <= '9'))
    {
        d = (uint32_t)(ch - '0');
    }
    else if ((base == 16u) && (ch >= 'a') && (ch <= 'f'))
    {
        d = (uint32_t)(ch - 'a') + 10u;
    }
    else if ((base == 16u) && (ch >= 'A') && (ch <= 'F'))
    {
        d = (uint32_t)(ch - 'A') + 10u;
    }
    else
    {
        return -1;
    }

    if (d >= base)
    {
        return -1;
    }
    return (int)d;
}

/* ---------------- 输出辅助 ---------------- */

void eda_cli_puts(const char *str)
{
    if (str != NULL)
    {
        eda_cli_write(str, cli_strlen(str));
    }
}

void eda_cli_putc(char ch)
{
    eda_cli_write(&ch, 1u);
}

void eda_cli_prompt(void)
{
    const char *p = g_cli.prompt;

    if (p == NULL)
    {
        p = EDA_CLI_PROMPT;
    }
    eda_cli_puts(p);
}

static void cli_puts_int(int32_t value)
{
    char buf[12];
    uint32_t pos = 0u;
    uint32_t mag;

    if (value < 0)
    {
        eda_cli_putc('-');
        mag = (uint32_t)(-(value + 1)) + 1u; // 避免 INT32_MIN 取负溢出
    }
    else
    {
        mag = (uint32_t)value;
    }

    do
    {
        buf[pos] = (char)('0' + (mag % 10u));
        pos++;
        mag /= 10u;
    } while (mag > 0u);

    while (pos > 0u)
    {
        pos--;
        eda_cli_putc(buf[pos]);
    }
}

/* ---------------- 参数解析 ---------------- */

bool eda_cli_parse_u32(const char *str, uint32_t *out)
{
    const char *p = str;
    uint32_t base = 10u;
    uint32_t v = 0u;

    if ((str == NULL) || (out == NULL))
    {
        return false;
    }
    if (*p == '+')
    {
        p++;
    }
    if (*p == '\0')
    {
        return false;
    }
    if ((p[0] == '0') && ((p[1] == 'x') || (p[1] == 'X')))
    {
        base = 16u;
        p += 2;
        if (*p == '\0')
        {
            return false;
        }
    }

    for (; *p != '\0'; p++)
    {
        const int d = cli_digit(*p, base);
        if (d < 0)
        {
            return false;
        }

        if (base == 16u)
        {
            if (v > 0x0FFFFFFFu)
            {
                return false;
            }
            v = (v << 4) + (uint32_t)d;
        }
        else
        {
            // UINT32_MAX = 4294967295
            if (v > 429496729u)
            {
                return false;
            }
            if ((v == 429496729u) && (d > 5))
            {
                return false;
            }
            v = (v * 10u) + (uint32_t)d;
        }
    }

    *out = v;
    return true;
}

bool eda_cli_parse_i32(const char *str, int32_t *out)
{
    const char *p = str;
    bool neg = false;
    uint32_t base = 10u;
    uint32_t v = 0u;

    if ((str == NULL) || (out == NULL))
    {
        return false;
    }
    if (*p == '-')
    {
        neg = true;
        p++;
    }
    else if (*p == '+')
    {
        p++;
    }
    if (*p == '\0')
    {
        return false;
    }
    if ((p[0] == '0') && ((p[1] == 'x') || (p[1] == 'X')))
    {
        base = 16u;
        p += 2;
        if (*p == '\0')
        {
            return false;
        }
    }

    for (; *p != '\0'; p++)
    {
        const int d = cli_digit(*p, base);
        if (d < 0)
        {
            return false;
        }

        if (base == 16u)
        {
            if (neg)
            {
                // 负数为 0x80000000 上限
                if (v > 0x08000000u)
                {
                    return false;
                }
                if ((v == 0x08000000u) && (d > 0))
                {
                    return false;
                }
            }
            else
            {
                // 正数为 0x7FFFFFFF 上限
                if (v > 0x07FFFFFFu)
                {
                    return false;
                }
            }
            v = (v << 4) + (uint32_t)d;
        }
        else
        {
            if (v > 214748364u)
            {
                return false;
            }
            if ((v == 214748364u) && (d > (neg ? 8 : 7)))
            {
                return false;
            }
            v = (v * 10u) + (uint32_t)d;
        }
    }

    if (neg)
    {
        if (v == 2147483648u)
        {
            *out = (-2147483647 - 1);
        }
        else
        {
            *out = -(int32_t)v;
        }
    }
    else
    {
        *out = (int32_t)v;
    }
    return true;
}

/* ---------------- 命令表与内置命令 ---------------- */

static const eda_cli_command_t *cli_find_cmd(const char *name)
{
    uint32_t i;

    if ((g_cli.cmds == NULL) || (name == NULL))
    {
        return NULL;
    }

    for (i = 0u; i < (uint32_t)g_cli.cmd_count; i++)
    {
        const eda_cli_command_t *cmd = &g_cli.cmds[i];

        if ((cmd->name != NULL) && cli_str_eq(cmd->name, name))
        {
            return cmd;
        }
    }
    return NULL;
}

static bool cli_has_help_cmd(void)
{
    return (cli_find_cmd("help") != NULL);
}

static void cli_print_cmd_line(const char *name, const char *help, uint32_t width)
{
    uint32_t len = cli_strlen(name);

    eda_cli_puts("  ");
    eda_cli_puts(name);

    if ((help == NULL) || (help[0] == '\0'))
    {
        eda_cli_puts("\r\n");
        return;
    }

    do
    {
        eda_cli_putc(' ');
        len++;
    } while (len < width);
    eda_cli_puts(help);
    eda_cli_puts("\r\n");
}

static int cli_builtin_help(int argc, char *argv[])
{
    uint32_t i;
    uint32_t width = 0u;
    bool has_user_help = cli_has_help_cmd();
    const bool builtin_list = !has_user_help;
    (void)argc;
    (void)argv;

    if (builtin_list)
    {
        width = 4u; // "help"
    }
    for (i = 0u; i < (uint32_t)g_cli.cmd_count; i++)
    {
        const char *name = g_cli.cmds[i].name;
        if (name != NULL)
        {
            const uint32_t len = cli_strlen(name);
            if (len > width)
            {
                width = len;
            }
        }
    }
    width += 2u; // 名称列后至少留两个空格

    eda_cli_puts("commands:\r\n");
    if (builtin_list)
    {
        cli_print_cmd_line("help", "show this help", width);
    }
    for (i = 0u; i < (uint32_t)g_cli.cmd_count; i++)
    {
        const eda_cli_command_t *cmd = &g_cli.cmds[i];
        if (cmd->name != NULL)
        {
            cli_print_cmd_line(cmd->name, cmd->help, width);
        }
    }
    return EDA_CLI_OK;
}

/* ---------------- 行内原地切分参数 ----------------
 * 规则：空白（空格/制表符）分隔；双引号内保留空白；
 * 引号内外均支持 \" \\ 转义，引号外还支持 "\ "（空格）；
 * 返回参数个数(>=0)，或 EDA_CLI_ERR_SYNTAX / EDA_CLI_ERR_ARG。 */
static int cli_tokenize(char *line, char *argv[], uint32_t max_args)
{
    uint32_t i = 0u;
    uint32_t out = 0u;
    uint32_t argc = 0u;

    for (;;)
    {
        bool in_quote = false;

        while (cli_is_space(line[i]))
        {
            i++;
        }
        if (line[i] == '\0')
        {
            break;
        }
        if (argc >= max_args)
        {
            return EDA_CLI_ERR_ARG;
        }

        argv[argc] = &line[out];
        argc++;

        for (;;)
        {
            const char c = line[i];

            if (c == '\0')
            {
                break;
            }

            if (in_quote)
            {
                if (c == '"')
                {
                    in_quote = false;
                    i++;
                }
                else if ((c == '\\') && ((line[i + 1] == '"') || (line[i + 1] == '\\')))
                {
                    line[out] = line[i + 1];
                    out++;
                    i += 2u;
                }
                else
                {
                    line[out] = c;
                    out++;
                    i++;
                }
            }
            else
            {
                if (c == '"')
                {
                    in_quote = true;
                    i++;
                }
                else if (cli_is_space(c))
                {
                    break;
                }
                else if ((c == '\\') &&
                         ((line[i + 1] == '"') || (line[i + 1] == '\\') || (line[i + 1] == ' ')))
                {
                    line[out] = line[i + 1];
                    out++;
                    i += 2u;
                }
                else
                {
                    line[out] = c;
                    out++;
                    i++;
                }
            }
        }

        if (in_quote)
        {
            return EDA_CLI_ERR_SYNTAX;
        }

        if (line[i] != '\0')
        {
            i++; // 先消耗一个分隔空白，避免写终止符时覆盖下一个字符
        }
        line[out] = '\0';
        out++;
    }

    return (int)argc;
}

static int cli_dispatch(char *line)
{
    char *argv[EDA_CLI_MAX_ARGS];
    int argc;
    int ret;
    const eda_cli_command_t *cmd;

    argc = cli_tokenize(line, argv, EDA_CLI_MAX_ARGS);
    if (argc < 0)
    {
        if (argc == EDA_CLI_ERR_SYNTAX)
        {
            eda_cli_puts("error: unterminated quote\r\n");
        }
        else
        {
            eda_cli_puts("error: too many arguments\r\n");
        }
        return argc;
    }

    if (argc == 0)
    {
        return EDA_CLI_OK;
    }

    cmd = cli_find_cmd(argv[0]);
    if (cmd != NULL)
    {
        if (cmd->handler == NULL)
        {
            eda_cli_puts("error: command has no handler\r\n");
            return EDA_CLI_ERR_FAIL;
        }
        ret = cmd->handler(argc, argv);
    }
    else if (cli_str_eq(argv[0], "help"))
    {
        ret = cli_builtin_help(argc, argv);
    }
    else
    {
        eda_cli_puts("unknown command: ");
        eda_cli_puts(argv[0]);
        eda_cli_puts("\r\n");
        return EDA_CLI_ERR_ARG;
    }

    if (ret != EDA_CLI_OK)
    {
        eda_cli_puts("error: command failed (");
        cli_puts_int((int32_t)ret);
        eda_cli_puts(")\r\n");
    }
    return ret;
}

/* ---------------- 行编辑辅助 ---------------- */

static void cli_erase_chars(uint16_t count)
{
    uint32_t i;

    for (i = 0u; i < (uint32_t)count; i++)
    {
        eda_cli_write("\b \b", 3u);
    }
}

static void cli_append_text(const char *text, uint32_t len)
{
    uint32_t i;

    for (i = 0u; i < len; i++)
    {
        if (g_cli.len >= (EDA_CLI_LINE_SIZE - 1u))
        {
            break;
        }
        g_cli.line[g_cli.len] = text[i];
        g_cli.len++;
        if (g_cli.echo)
        {
            eda_cli_write(&text[i], 1u);
        }
    }
    g_cli.line[g_cli.len] = '\0';
}

/* ---------------- 历史记录 ---------------- */

#if EDA_CLI_HISTORY_SIZE > 0

static uint8_t cli_hist_slot(uint8_t offset)
{
    const uint32_t idx = (uint32_t)g_cli.hist_head +
                         (uint32_t)EDA_CLI_HISTORY_SIZE - 1u - (uint32_t)offset;
    return (uint8_t)(idx % (uint32_t)EDA_CLI_HISTORY_SIZE);
}

static void cli_hist_add(const char *line, uint16_t len)
{
    uint8_t slot;

    g_cli.hist_pos = -1;
    if (len == 0u)
    {
        return;
    }

    if (g_cli.hist_count > 0u)
    {
        const char *newest = g_cli.history[cli_hist_slot(0u)];
        if ((cli_strlen(newest) == (uint32_t)len) && (memcmp(newest, line, len) == 0))
        {
            return; // 与上一条相同，不重复记录
        }
    }

    slot = g_cli.hist_head;
    memcpy(g_cli.history[slot], line, len);
    g_cli.history[slot][len] = '\0';
    g_cli.hist_head = (uint8_t)(((uint32_t)slot + 1u) % (uint32_t)EDA_CLI_HISTORY_SIZE);
    if ((uint32_t)g_cli.hist_count < (uint32_t)EDA_CLI_HISTORY_SIZE)
    {
        g_cli.hist_count++;
    }
}

static void cli_replace_line(const char *text, uint16_t len)
{
    if (g_cli.echo)
    {
        cli_erase_chars(g_cli.len);
    }
    if ((text != NULL) && (len > 0u))
    {
        memcpy(g_cli.line, text, len);
    }
    g_cli.len = len;
    g_cli.line[len] = '\0';
    if (g_cli.echo && (len > 0u))
    {
        eda_cli_write(g_cli.line, len);
    }
}

static void cli_hist_show(int16_t pos)
{
    const char *entry = g_cli.history[cli_hist_slot((uint8_t)pos)];
    uint32_t len = cli_strlen(entry);

    if (len > (EDA_CLI_LINE_SIZE - 1u))
    {
        len = EDA_CLI_LINE_SIZE - 1u;
    }
    cli_replace_line(entry, (uint16_t)len);
    g_cli.hist_pos = pos;
}

static void cli_hist_up(void)
{
    if (g_cli.hist_count == 0u)
    {
        return;
    }

    if (g_cli.hist_pos < 0)
    {
        cli_hist_show(0);
    }
    else if (((uint32_t)g_cli.hist_pos + 1u) < (uint32_t)g_cli.hist_count)
    {
        cli_hist_show((int16_t)(g_cli.hist_pos + 1));
    }
}

static void cli_hist_down(void)
{
    if (g_cli.hist_pos < 0)
    {
        return;
    }

    if (g_cli.hist_pos > 0)
    {
        cli_hist_show((int16_t)(g_cli.hist_pos - 1));
    }
    else
    {
        cli_replace_line(NULL, 0u);
        g_cli.hist_pos = -1;
    }
}

#endif /* EDA_CLI_HISTORY_SIZE > 0 */

/* ---------------- Tab 补全 ---------------- */

// 仅在输入第一个参数（命令名）且未含引号/转义时补全
static bool cli_can_complete(void)
{
    uint32_t i;

    for (i = 0u; i < (uint32_t)g_cli.len; i++)
    {
        const char ch = g_cli.line[i];
        if (cli_is_space(ch) || (ch == '"') || (ch == '\\'))
        {
            return false;
        }
    }
    return true;
}

typedef struct
{
    const char *first;      // 第一个匹配的命令名
    uint32_t common_len;    // 所有匹配项的公共前缀长度
    uint32_t matches;       // 匹配数量
} cli_complete_ctx_t;

static void cli_complete_add(cli_complete_ctx_t *ctx, const char *name)
{
    if (ctx->matches == 0u)
    {
        ctx->first = name;
        ctx->common_len = cli_strlen(name);
    }
    else
    {
        uint32_t k = 0u;
        while ((k < ctx->common_len) && (name[k] == ctx->first[k]))
        {
            k++;
        }
        ctx->common_len = k;
    }
    ctx->matches++;
}

static void cli_tab_complete(void)
{
    cli_complete_ctx_t ctx;
    uint32_t i;

    ctx.first = NULL;
    ctx.common_len = 0u;
    ctx.matches = 0u;

    if ((g_cli.len == 0u) || !cli_can_complete())
    {
        return;
    }

    if (!cli_has_help_cmd() && cli_starts_with("help", g_cli.line, (uint32_t)g_cli.len))
    {
        cli_complete_add(&ctx, "help");
    }
    for (i = 0u; i < (uint32_t)g_cli.cmd_count; i++)
    {
        const eda_cli_command_t *cmd = &g_cli.cmds[i];
        if ((cmd->name != NULL) && cli_starts_with(cmd->name, g_cli.line, (uint32_t)g_cli.len))
        {
            cli_complete_add(&ctx, cmd->name);
        }
    }

    if (ctx.matches == 0u)
    {
        return;
    }

    g_cli.hist_pos = -1;
    if (ctx.matches == 1u)
    {
        const uint32_t name_len = cli_strlen(ctx.first);
        if (name_len > (uint32_t)g_cli.len)
        {
            cli_append_text(ctx.first + g_cli.len, name_len - (uint32_t)g_cli.len);
        }
        cli_append_text(" ", 1u);
    }
    else if (ctx.common_len > (uint32_t)g_cli.len)
    {
        cli_append_text(ctx.first + g_cli.len, ctx.common_len - (uint32_t)g_cli.len);
    }
}

/* ---------------- 行编辑与命令执行 ---------------- */

static void cli_enter(void)
{
    g_cli.esc_state = CLI_ESC_NONE;
    g_cli.line[g_cli.len] = '\0';

    eda_cli_write("\r\n", 2u);

#if EDA_CLI_HISTORY_SIZE > 0
    cli_hist_add(g_cli.line, g_cli.len);
#else
    g_cli.hist_pos = -1;
#endif

    if (g_cli.len > 0u)
    {
        (void)cli_dispatch(g_cli.line);
    }

    g_cli.len = 0u;
    g_cli.line[0] = '\0';
    g_cli.hist_pos = -1;
    eda_cli_prompt();
}

static void cli_cancel_line(void)
{
    if (g_cli.echo)
    {
        cli_erase_chars(g_cli.len);
    }
    eda_cli_write("^C\r\n", 4u);

    g_cli.len = 0u;
    g_cli.line[0] = '\0';
    g_cli.hist_pos = -1;
    g_cli.esc_state = CLI_ESC_NONE;
    eda_cli_prompt();
}

static void cli_feed_char(uint8_t ch)
{
    // ANSI 转义序列：ESC [ x 或 ESC O x（方向键）
    if (g_cli.esc_state == CLI_ESC_START)
    {
        if ((ch == (uint8_t)'[') || (ch == (uint8_t)'O'))
        {
            g_cli.esc_state = CLI_ESC_CSI;
        }
        else if (ch == 0x1Bu)
        {
            g_cli.esc_state = CLI_ESC_START;
        }
        else
        {
            g_cli.esc_state = CLI_ESC_NONE;
        }
        return;
    }

    if (g_cli.esc_state == CLI_ESC_CSI)
    {
        g_cli.esc_state = CLI_ESC_NONE;
        if (ch == (uint8_t)'A')
        {
#if EDA_CLI_HISTORY_SIZE > 0
            cli_hist_up();
#endif
        }
        else if (ch == (uint8_t)'B')
        {
#if EDA_CLI_HISTORY_SIZE > 0
            cli_hist_down();
#endif
        }
        else
        {
            // 其他序列（左右移动等）暂不支持，忽略
        }
        return;
    }

    if (ch == 0x1Bu)
    {
        g_cli.last_cr = false;
        g_cli.esc_state = CLI_ESC_START;
        return;
    }

    // 回车：'\r'、'\n' 均可；"\r\n" 视为一次回车
    if ((ch == (uint8_t)'\r') || (ch == (uint8_t)'\n'))
    {
        if ((ch == (uint8_t)'\n') && g_cli.last_cr)
        {
            g_cli.last_cr = false;
            return;
        }
        g_cli.last_cr = (ch == (uint8_t)'\r');
        cli_enter();
        return;
    }
    g_cli.last_cr = false;

    if ((ch == 0x08u) || (ch == 0x7Fu)) // 退格 / DEL
    {
        if (g_cli.len > 0u)
        {
            g_cli.len--;
            g_cli.line[g_cli.len] = '\0';
            g_cli.hist_pos = -1;
            if (g_cli.echo)
            {
                eda_cli_write("\b \b", 3u);
            }
        }
        return;
    }

    if (ch == 0x03u) // Ctrl+C：取消当前行
    {
        cli_cancel_line();
        return;
    }

    if (ch == 0x15u) // Ctrl+U：清空当前行
    {
        if (g_cli.echo)
        {
            cli_erase_chars(g_cli.len);
        }
        g_cli.len = 0u;
        g_cli.line[0] = '\0';
        g_cli.hist_pos = -1;
        return;
    }

    if (ch == 0x09u) // Tab：补全
    {
        cli_tab_complete();
        return;
    }

    if ((ch >= 0x20u) && (ch <= 0x7Eu)) // 可打印 ASCII
    {
        if (g_cli.len < (EDA_CLI_LINE_SIZE - 1u))
        {
            const char c = (char)ch;
            g_cli.line[g_cli.len] = c;
            g_cli.len++;
            g_cli.line[g_cli.len] = '\0';
            g_cli.hist_pos = -1;
            if (g_cli.echo)
            {
                eda_cli_write(&c, 1u);
            }
        }
        return;
    }
}

/* ---------------- 对外接口 ---------------- */

void eda_cli_init(const eda_cli_command_t *cmds, uint16_t count)
{
    memset(&g_cli, 0, sizeof(g_cli));
    g_cli.cmds = cmds;
    g_cli.cmd_count = (cmds != NULL) ? count : 0u;
    g_cli.echo = true;
    g_cli.hist_pos = -1;
    g_cli.active = true;
}

void eda_cli_set_prompt(const char *prompt)
{
    g_cli.prompt = prompt;
}

void eda_cli_set_echo(bool enable)
{
    g_cli.echo = enable;
}

void eda_cli_poll(void)
{
    uint8_t rx_buf[EDA_CLI_RX_BUDGET];
    uint32_t budget = EDA_CLI_RX_BUDGET;

    if (!g_cli.active)
    {
        return;
    }

    if (!g_cli.started)
    {
        g_cli.started = true;
        eda_cli_prompt();
    }

    while (budget > 0u)
    {
        uint32_t n = eda_cli_read(rx_buf, budget);
        uint32_t i;

        if (n == 0u)
        {
            break;
        }
        if (n > budget)
        {
            n = budget; // 防御：读取实现返回超过请求长度时截断
        }

        for (i = 0u; i < n; i++)
        {
            cli_feed_char(rx_buf[i]);
        }
        budget -= n;
    }
}

int eda_cli_exec(const char *line)
{
    char buf[EDA_CLI_LINE_SIZE];
    uint32_t i = 0u;

    if (line == NULL)
    {
        return EDA_CLI_ERR_ARG;
    }

    while ((i < (EDA_CLI_LINE_SIZE - 1u)) && (line[i] != '\0'))
    {
        buf[i] = line[i];
        i++;
    }
    if (line[i] != '\0')
    {
        eda_cli_puts("error: line too long\r\n");
        return EDA_CLI_ERR_ARG;
    }
    buf[i] = '\0';

    return cli_dispatch(buf);
}
