
#include <limits.h>
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>

#include "printf.h"
#include "../terminal/terminal.h"

enum length_modifier
{
    LENGTH_DEFAULT,
    LENGTH_CHAR,
    LENGTH_SHORT,
    LENGTH_LONG,
    LENGTH_LONG_LONG,
    LENGTH_SIZE,
    LENGTH_PTRDIFF,
    LENGTH_INTMAX
};

struct format_flags
{
    int left;
    int plus;
    int space;
    int alternate;
    int zero;
};

static void emit_char(char character, size_t *count)
{
    terminal_putchar(character);
    (*count)++;
}

static void emit_repeat(char character, size_t amount, size_t *count)
{
    while (amount > 0)
    {
        emit_char(character, count);
        amount--;
    }
}

static int parse_decimal(const char **format)
{
    int value = 0;

    while (**format >= '0' && **format <= '9')
    {
        int digit = **format - '0';

        if (value > (INT_MAX - digit) / 10)
            value = INT_MAX;
        else
            value = value * 10 + digit;

        (*format)++;
    }

    return value;
}

static uintmax_t get_unsigned_argument(
    va_list *args,
    enum length_modifier length
)
{
    switch (length)
    {
        case LENGTH_CHAR:
            return (unsigned char)va_arg(*args, int);

        case LENGTH_SHORT:
            return (unsigned short)va_arg(*args, int);

        case LENGTH_LONG:
            return va_arg(*args, unsigned long);

        case LENGTH_LONG_LONG:
            return va_arg(*args, unsigned long long);

        case LENGTH_SIZE:
            return va_arg(*args, size_t);

        case LENGTH_PTRDIFF:
            return va_arg(*args, size_t);

        case LENGTH_INTMAX:
            return va_arg(*args, uintmax_t);

        default:
            return va_arg(*args, unsigned int);
    }
}

static intmax_t get_signed_argument(
    va_list *args,
    enum length_modifier length
)
{
    switch (length)
    {
        case LENGTH_CHAR:
            return (signed char)va_arg(*args, int);

        case LENGTH_SHORT:
            return (short)va_arg(*args, int);

        case LENGTH_LONG:
            return va_arg(*args, long);

        case LENGTH_LONG_LONG:
            return va_arg(*args, long long);

        case LENGTH_SIZE:
        case LENGTH_PTRDIFF:
            return va_arg(*args, ptrdiff_t);

        case LENGTH_INTMAX:
            return va_arg(*args, intmax_t);

        default:
            return va_arg(*args, int);
    }
}

static void emit_string(
    const char *string,
    int precision,
    int width,
    int left,
    size_t *count
)
{
    if (string == NULL)
        string = "(null)";

    size_t length = 0;

    while (string[length] != '\0' &&
           (precision < 0 || length < (size_t)precision))
    {
        length++;
    }

    size_t padding = width > 0 && (size_t)width > length
        ? (size_t)width - length
        : 0;

    if (!left)
        emit_repeat(' ', padding, count);

    for (size_t i = 0; i < length; i++)
        emit_char(string[i], count);

    if (left)
        emit_repeat(' ', padding, count);
}

static void emit_number(
    uintmax_t value,
    int negative,
    unsigned int base,
    int uppercase,
    int is_signed,
    int is_pointer,
    struct format_flags flags,
    int width,
    int precision,
    size_t *count
)
{
    char digits[sizeof(uintmax_t) * 8];
    size_t digit_count = 0;

    int nonzero = value != 0;

    if (value != 0 || precision != 0)
    {
        do
        {
            unsigned int digit = (unsigned int)(value % base);
            value /= base;

            if (digit < 10)
                digits[digit_count++] = (char)('0' + digit);
            else
                digits[digit_count++] =
                    (char)((uppercase ? 'A' : 'a') + digit - 10);

        } while (value != 0);
    }

    char prefix[3];
    size_t prefix_length = 0;

    if (negative)
        prefix[prefix_length++] = '-';
    else if (is_signed && flags.plus)
        prefix[prefix_length++] = '+';
    else if (is_signed && flags.space)
        prefix[prefix_length++] = ' ';

    if (is_pointer)
    {
        prefix[prefix_length++] = '0';
        prefix[prefix_length++] = 'x';
    }
    else if (flags.alternate && base == 16 && nonzero)
    {
        prefix[prefix_length++] = '0';
        prefix[prefix_length++] = uppercase ? 'X' : 'x';
    }

    size_t precision_zeroes = 0;

    if (precision >= 0 && (size_t)precision > digit_count)
        precision_zeroes = (size_t)precision - digit_count;

    if (flags.alternate && base == 8 &&
        (digit_count == 0 ||
         (digits[digit_count - 1] != '0' &&
          precision_zeroes == 0)))
    {
        precision_zeroes++;
    }

    size_t field_length =
        prefix_length + precision_zeroes + digit_count;

    size_t padding = width > 0 && (size_t)width > field_length
        ? (size_t)width - field_length
        : 0;

    int zero_padding = flags.zero &&
                       !flags.left &&
                       precision < 0;

    if (!flags.left && !zero_padding)
        emit_repeat(' ', padding, count);

    for (size_t i = 0; i < prefix_length; i++)
        emit_char(prefix[i], count);

    if (zero_padding)
        emit_repeat('0', padding, count);

    emit_repeat('0', precision_zeroes, count);

    while (digit_count > 0)
        emit_char(digits[--digit_count], count);

    if (flags.left)
        emit_repeat(' ', padding, count);
}

int kvprintf(const char *format, va_list args)
{
    if (format == NULL)
        return -1;

    va_list arguments;
    va_copy(arguments, args);

    size_t count = 0;

    while (*format != '\0')
    {
        if (*format != '%')
        {
            emit_char(*format++, &count);
            continue;
        }

        format++;

        struct format_flags flags = {0};

        int parsing_flags = 1;

        while (parsing_flags)
        {
            switch (*format)
            {
                case '-': flags.left = 1; format++; break;
                case '+': flags.plus = 1; format++; break;
                case ' ': flags.space = 1; format++; break;
                case '#': flags.alternate = 1; format++; break;
                case '0': flags.zero = 1; format++; break;

                default:
                    parsing_flags = 0;
                    break;
            }
        }

        int width = 0;

        if (*format == '*')
        {
            int argument_width = va_arg(arguments, int);
            format++;

            if (argument_width < 0)
            {
                flags.left = 1;

                width = argument_width == INT_MIN
                    ? INT_MAX
                    : -argument_width;
            }
            else
            {
                width = argument_width;
            }
        }
        else
        {
            width = parse_decimal(&format);
        }

        int precision = -1;

        if (*format == '.')
        {
            format++;

            if (*format == '*')
            {
                precision = va_arg(arguments, int);
                format++;

                if (precision < 0)
                    precision = -1;
            }
            else
            {
                precision = parse_decimal(&format);
            }
        }

        enum length_modifier length = LENGTH_DEFAULT;

        if (*format == 'h')
        {
            format++;

            if (*format == 'h')
            {
                length = LENGTH_CHAR;
                format++;
            }
            else
            {
                length = LENGTH_SHORT;
            }
        }
        else if (*format == 'l')
        {
            format++;

            if (*format == 'l')
            {
                length = LENGTH_LONG_LONG;
                format++;
            }
            else
            {
                length = LENGTH_LONG;
            }
        }
        else if (*format == 'z')
        {
            length = LENGTH_SIZE;
            format++;
        }
        else if (*format == 't')
        {
            length = LENGTH_PTRDIFF;
            format++;
        }
        else if (*format == 'j')
        {
            length = LENGTH_INTMAX;
            format++;
        }

        char conversion = *format;

        if (conversion == '\0')
        {
            emit_char('%', &count);
            break;
        }

        format++;

        switch (conversion)
        {
            case '%':
                emit_char('%', &count);
                break;

            case 'c':
            {
                char character = (char)va_arg(arguments, int);

                size_t padding = width > 1
                    ? (size_t)width - 1
                    : 0;

                if (!flags.left)
                    emit_repeat(' ', padding, &count);

                emit_char(character, &count);

                if (flags.left)
                    emit_repeat(' ', padding, &count);

                break;
            }

            case 's':
                emit_string(
                    va_arg(arguments, const char *),
                    precision,
                    width,
                    flags.left,
                    &count
                );
                break;

            case 'd':
            case 'i':
            {
                intmax_t signed_value =
                    get_signed_argument(&arguments, length);

                int negative = signed_value < 0;

                uintmax_t magnitude = negative
                    ? (uintmax_t)(-(signed_value + 1)) + 1
                    : (uintmax_t)signed_value;

                emit_number(
                    magnitude,
                    negative,
                    10,
                    0,
                    1,
                    0,
                    flags,
                    width,
                    precision,
                    &count
                );

                break;
            }

            case 'u':
            case 'o':
            case 'x':
            case 'X':
            {
                unsigned int base = conversion == 'o'
                    ? 8
                    : (conversion == 'u' ? 10 : 16);

                emit_number(
                    get_unsigned_argument(&arguments, length),
                    0,
                    base,
                    conversion == 'X',
                    0,
                    0,
                    flags,
                    width,
                    precision,
                    &count
                );

                break;
            }

            case 'p':
                emit_number(
                    (uintptr_t)va_arg(arguments, void *),
                    0,
                    16,
                    0,
                    0,
                    1,
                    flags,
                    width,
                    precision,
                    &count
                );

                break;

            default:
                emit_char('%', &count);
                emit_char(conversion, &count);
                break;
        }
    }

    va_end(arguments);

    return count > INT_MAX ? -1 : (int)count;
}

int kprintf(const char *format, ...)
{
    va_list args;

    va_start(args, format);

    int result = kvprintf(format, args);

    va_end(args);

    return result;
}
