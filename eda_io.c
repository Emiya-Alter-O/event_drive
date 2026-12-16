//utf-8
#include "eda_io.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>

typedef enum
{
    IO_LEN_DEFAULT = 0, // int / unsigned int
    IO_LEN_LONG,        // long / unsigned long
} io_len_t;

typedef struct
{
    char     buf[EDA_IO_BUF_SIZE];
    uint32_t len;       // 当前缓存中的字节数
    uint32_t total;     // 累计已格式化的字节数
} eda_io_sink_t;

_Static_assert(EDA_IO_BUF_SIZE > 0u, "EDA_IO_BUF_SIZE must be greater than 0");

// 底层数据流输出打桩：默认空实现，用户可在其他源文件定义同名强符号覆盖
__attribute__((weak)) void eda_io_write(const char *data, uint32_t len)
{
    (void)data;
    (void)len;
}

static void io_flush(eda_io_sink_t *sink)
{
    if (sink->len > 0u)
    {
        eda_io_write(sink->buf, sink->len);
        sink->len = 0u;
    }
}

static void io_putc(eda_io_sink_t *sink, char ch)
{
    if (sink->len >= EDA_IO_BUF_SIZE)
    {
        io_flush(sink);
    }

    sink->buf[sink->len] = ch;
    sink->len++;
    sink->total++;
}

static void io_puts_n(eda_io_sink_t *sink, const char *str, uint32_t len)
{
    uint32_t i;

    for (i = 0u; i < len; i++)
    {
        io_putc(sink, str[i]);
    }
}

static void io_pad(eda_io_sink_t *sink, uint32_t count, char ch)
{
    while (count > 0u)
    {
        io_putc(sink, ch);
        count--;
    }
}

// 输出一个字段：符号 + 前缀 + 前导零 + 主体，按宽度左右补齐
static void io_emit_field(eda_io_sink_t *sink,
                          char sign,
                          const char *prefix,
                          uint32_t prefix_len,
                          uint32_t zeros,
                          const char *body,
                          uint32_t body_len,
                          uint32_t width,
                          bool left)
{
    const uint32_t sign_len = (sign != '\0') ? 1u : 0u;
    const uint32_t content_len = sign_len + prefix_len + zeros + body_len;
    const uint32_t pad = (width > content_len) ? (width - content_len) : 0u;

    if (!left)
    {
        io_pad(sink, pad, ' ');
    }

    if (sign != '\0')
    {
        io_putc(sink, sign);
    }

    if ((prefix != NULL) && (prefix_len > 0u))
    {
        io_puts_n(sink, prefix, prefix_len);
    }

    io_pad(sink, zeros, '0');
    io_puts_n(sink, body, body_len);

    if (left)
    {
        io_pad(sink, pad, ' ');
    }
}

// 无符号整数转字符串（8/10/16 进制），返回长度，不写结束符
static uint32_t io_utoa(unsigned long value, uint32_t base, bool upper, char *buf)
{
    static const char digits_lower[] = "0123456789abcdef";
    static const char digits_upper[] = "0123456789ABCDEF";
    const char *digits = upper ? digits_upper : digits_lower;
    uint32_t len = 0u;
    uint32_t i;
    uint32_t j;

    if (value == 0u)
    {
        buf[0] = '0';
        return 1u;
    }

    while (value > 0u)
    {
        uint32_t rem;

        if (base == 16u)
        {
            rem = (uint32_t)(value & 0x0Fu);
            value >>= 4;
        }
        else if (base == 8u)
        {
            rem = (uint32_t)(value & 0x07u);
            value >>= 3;
        }
        else
        {
            rem = (uint32_t)(value % 10u);
            value /= 10u;
        }

        buf[len] = digits[rem];
        len++;
    }

    for (i = 0u, j = len - 1u; i < j; i++, j--)
    {
        const char tmp = buf[i];
        buf[i] = buf[j];
        buf[j] = tmp;
    }

    return len;
}

// 输出无符号整数及其符号/前缀/精度/宽度补齐
static void io_emit_number(eda_io_sink_t *sink,
                           unsigned long value,
                           uint32_t base,
                           bool upper,
                           bool negative,
                           bool plus,
                           bool space,
                           bool alt,
                           uint32_t width,
                           uint32_t prec,
                           bool has_prec,
                           bool left,
                           bool zero)
{
    char num[24];
    uint32_t len;
    char sign = '\0';
    const char *prefix = NULL;
    uint32_t prefix_len = 0u;
    uint32_t zeros = 0u;

    len = io_utoa(value, base, upper, num);

    if (base == 10u)
    {
        if (negative)
        {
            sign = '-';
        }
        else if (plus)
        {
            sign = '+';
        }
        else if (space)
        {
            sign = ' ';
        }
    }

    if ((base == 16u) && alt && (value != 0u))
    {
        prefix = upper ? "0X" : "0x";
        prefix_len = 2u;
    }

    if (has_prec)
    {
        if (prec > len)
        {
            zeros = prec - len;
        }
        if ((value == 0u) && (prec == 0u))
        {
            len = 0u;
        }
    }
    else if (zero && !left)
    {
        const uint32_t sign_len = (sign != '\0') ? 1u : 0u;
        const uint32_t content_len = sign_len + prefix_len + len;

        if (width > content_len)
        {
            zeros = width - content_len;
        }
    }

    if (base == 8u && alt)
    {
        if ((value != 0u) && (zeros == 0u))
        {
            prefix = "0";
            prefix_len = 1u;
        }
        else if ((value == 0u) && (len == 0u))
        {
            prefix = "0";
            prefix_len = 1u;
        }
    }

    io_emit_field(sink, sign, prefix, prefix_len, zeros, num, len, width, left);
}

static void io_emit_signed(eda_io_sink_t *sink,
                           long value,
                           bool plus,
                           bool space,
                           uint32_t width,
                           uint32_t prec,
                           bool has_prec,
                           bool left,
                           bool zero)
{
    const bool negative = (value < 0);
    const unsigned long mag = negative ? (0UL - (unsigned long)value) : (unsigned long)value;

    io_emit_number(sink, mag, 10u, false, negative, plus, space, false,
                   width, prec, has_prec, left, zero);
}

// 输出不支持的格式项（从 item 到 spec），返回推进后的格式指针
static const char *io_emit_raw_spec(eda_io_sink_t *sink, const char *item, const char *spec)
{
    const char *p;

    io_putc(sink, '%');

    for (p = item; p < spec; p++)
    {
        io_putc(sink, *p);
    }

    if (*spec != '\0')
    {
        io_putc(sink, *spec);
        return spec + 1;
    }

    return spec;
}

int eda_printf(const char *fmt, ...)
{
    eda_io_sink_t sink;
    va_list ap;

    if (fmt == NULL)
    {
        return 0;
    }

    sink.len = 0u;
    sink.total = 0u;

    va_start(ap, fmt);

    while (*fmt != '\0')
    {
        const char *item;
        bool left = false;
        bool zero = false;
        bool plus = false;
        bool space = false;
        bool alt = false;
        bool bad = false;
        bool short_mod = false;
        bool has_prec = false;
        uint32_t width = 0u;
        uint32_t prec = 0u;
        io_len_t length = IO_LEN_DEFAULT;

        if (*fmt != '%')
        {
            io_putc(&sink, *fmt);
            fmt++;
            continue;
        }

        fmt++; // 跳过 '%'

        if (*fmt == '%')
        {
            io_putc(&sink, '%');
            fmt++;
            continue;
        }

        item = fmt;

        // 标志位
        for (;;)
        {
            if (*fmt == '-')
            {
                left = true;
            }
            else if (*fmt == '0')
            {
                zero = true;
            }
            else if (*fmt == '+')
            {
                plus = true;
            }
            else if (*fmt == ' ')
            {
                space = true;
            }
            else if (*fmt == '#')
            {
                alt = true;
            }
            else
            {
                break;
            }
            fmt++;
        }

        // 宽度
        if (*fmt == '*')
        {
            const int w = va_arg(ap, int);
            if (w < 0)
            {
                left = true;
                width = 0u - (uint32_t)w;
            }
            else
            {
                width = (uint32_t)w;
            }
            fmt++;
        }
        else
        {
            while ((*fmt >= '0') && (*fmt <= '9'))
            {
                width = (width * 10u) + (uint32_t)(*fmt - '0');
                fmt++;
            }
        }

        // 精度
        if (*fmt == '.')
        {
            fmt++;
            has_prec = true;

            if (*fmt == '*')
            {
                const int p_val = va_arg(ap, int);
                if (p_val < 0)
                {
                    has_prec = false;
                }
                else
                {
                    prec = (uint32_t)p_val;
                }
                fmt++;
            }
            else
            {
                while ((*fmt >= '0') && (*fmt <= '9'))
                {
                    prec = (prec * 10u) + (uint32_t)(*fmt - '0');
                    fmt++;
                }
            }
        }

        // 长度修饰符：h/hh 参数已提升为 int，可直接按 int 读取；仅支持 l
        if (*fmt == 'h')
        {
            short_mod = true;
            fmt++;
            if (*fmt == 'h')
            {
                fmt++;
            }
        }
        else if (*fmt == 'l')
        {
            fmt++;
            if (*fmt == 'l')
            {
                fmt++;
                bad = true; // 不支持 64 位长度修饰
            }
            else
            {
                length = IO_LEN_LONG;
            }
        }
        else if ((*fmt == 'j') || (*fmt == 'z') || (*fmt == 't') || (*fmt == 'L'))
        {
            fmt++;
            bad = true;
        }

        if (bad)
        {
            fmt = io_emit_raw_spec(&sink, item, fmt);
            continue;
        }

        switch (*fmt)
        {
            case 'c':
            {
                char ch;

                if (short_mod || (length != IO_LEN_DEFAULT))
                {
                    fmt = io_emit_raw_spec(&sink, item, fmt);
                    break;
                }

                ch = (char)va_arg(ap, int);
                io_emit_field(&sink, '\0', NULL, 0u, 0u, &ch, 1u, width, left);
                fmt++;
                break;
            }

            case 's':
            {
                const char *str;
                uint32_t len = 0u;

                if (short_mod || (length != IO_LEN_DEFAULT))
                {
                    fmt = io_emit_raw_spec(&sink, item, fmt);
                    break;
                }

                str = va_arg(ap, const char *);
                if (str == NULL)
                {
                    str = "(null)";
                }

                while ((!has_prec || (len < prec)) && (str[len] != '\0'))
                {
                    len++;
                }

                io_emit_field(&sink, '\0', NULL, 0u, 0u, str, len, width, left);
                fmt++;
                break;
            }

            case 'p':
            {
                uintptr_t ptr;
                char num[24];
                uint32_t len;
                uint32_t ptr_width;
                uint32_t zeros;

                if (short_mod || (length != IO_LEN_DEFAULT))
                {
                    fmt = io_emit_raw_spec(&sink, item, fmt);
                    break;
                }

                ptr = (uintptr_t)va_arg(ap, void *);
                len = io_utoa((unsigned long)ptr, 16u, false, num);
                ptr_width = (uint32_t)(sizeof(void *) * 2u);
                zeros = (ptr_width > len) ? (ptr_width - len) : 0u;

                io_emit_field(&sink, '\0', "0x", 2u, zeros, num, len, width, left);
                fmt++;
                break;
            }

            case 'd':
            case 'i':
            {
                long value;

                if (length == IO_LEN_LONG)
                {
                    value = va_arg(ap, long);
                }
                else
                {
                    value = (long)va_arg(ap, int);
                }

                io_emit_signed(&sink, value, plus, space, width, prec, has_prec, left, zero);
                fmt++;
                break;
            }

            case 'u':
            case 'o':
            case 'x':
            case 'X':
            {
                unsigned long value;
                uint32_t base;
                bool upper;
                bool prefix_alt;

                if (length == IO_LEN_LONG)
                {
                    value = va_arg(ap, unsigned long);
                }
                else
                {
                    value = (unsigned long)va_arg(ap, unsigned int);
                }

                if (*fmt == 'u')
                {
                    base = 10u;
                    upper = false;
                    prefix_alt = false;
                }
                else if (*fmt == 'o')
                {
                    base = 8u;
                    upper = false;
                    prefix_alt = alt;
                }
                else
                {
                    base = 16u;
                    upper = (*fmt == 'X');
                    prefix_alt = alt;
                }

                io_emit_number(&sink, value, base, upper, false, false, false, prefix_alt,
                               width, prec, has_prec, left, zero);
                fmt++;
                break;
            }

            default:
            {
                fmt = io_emit_raw_spec(&sink, item, fmt);
                break;
            }
        }
    }

    io_flush(&sink);
    va_end(ap);

    return (int)sink.total;
}
