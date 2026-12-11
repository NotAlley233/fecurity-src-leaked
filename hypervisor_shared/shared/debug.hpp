#ifndef DEBUG_ALREADY_INCLUDED
#define DEBUG_ALREADY_INCLUDED

#include <bitset>
#include <stdarg.h>
#include <stl/threading.hpp>

#ifdef DEBUG
#define USE_DEBUG_PRINTS 1
#else
#define USE_DEBUG_PRINTS 0
#endif

#if USE_DEBUG_PRINTS

#ifndef DBG_COM_PORT_ADDR
#define DBG_COM_PORT_ADDR 0x2F8
#endif



void Outbyte(char Char)
{
    for (int i = 0x3000; i && !(_inbyte(DBG_COM_PORT_ADDR + 5) & 0x20); i--)
    {
	    _mm_pause();
    }

	_outbyte(DBG_COM_PORT_ADDR, Char);
}

namespace dbg
{
    constexpr char alphabet[] = "0123456789ABCDEF";
    auto debug_print_decimal(long long number, int show_zeros = 1) -> void;
    auto debug_print_string(const char* _string) -> void;
    auto debug_print_hex(ULONG64 number, int show_zeros) -> void;
    auto debug_print_bool(bool boolean_value, bool upper_case = false) -> void;

    auto print(const char* format, ...) -> void;
    auto message(const char* msg) -> void;
    auto new_line() -> void;
}


auto dbg::debug_print_decimal(long long number, int show_zeros) -> void
{
    if (number < 0)
    {
        Outbyte('-');
        number = -number;
    }

    char queue[16] = {0};
    char* queue_end = &queue[0];

    for (auto d = 1000000000000000000; d != 0; d /= 10)
    {
        *queue_end++ = alphabet[(number / d) % 10];
    }

    char* queue_start = queue_end - 1;
    for (; *queue_start; queue_start--)
    {
        show_zeros--;
        if (*queue_start == '0' && show_zeros < 0)
        {
            queue_start++;
            break;
        }

        if (queue_start == &queue[0])
            break;
    }

    for (char* it = queue_start; it != queue_end; it++)
    {
        Outbyte(*it);
    }
}

auto dbg::debug_print_hex(ULONG64 number, int show_zeros) -> void
{
    char queue[16] = {0};
    char* queue_end = &queue[0];
    for (auto d = 0x1000000000000000; d != 0; d /= 0x10)
    {
        *queue_end++ = alphabet[(number / d) % 0x10];
    }
    char* queue_start = queue_end - 1;
    for (; *queue_start; queue_start--)
    {
        show_zeros--;

        if (*queue_start == '0' && show_zeros < 0)
        {
            queue_start++;
            break;
        }

        if (queue_start == &queue[0])
            break;
    }

    for (char* it = queue_start; it != queue_end; it++)
    {
        Outbyte(*it);
    }
}

auto dbg::debug_print_string(const char* _string) -> void
{
    while (*_string) Outbyte(*_string++);
}

auto dbg::debug_print_bool(bool boolean_value, bool upper_case) -> void
{
    if(boolean_value)
    {
        if(upper_case)
        {
            Outbyte('T');
            Outbyte('R');
            Outbyte('U');
            Outbyte('E');
        }
        else
        {
            Outbyte('t');
            Outbyte('r');
            Outbyte('u');
            Outbyte('e');
        }
    }
    else
    {
        if (upper_case)
        {
            Outbyte('F');
            Outbyte('A');
            Outbyte('L');
            Outbyte('S');
            Outbyte('E');
        }
        else
        {
            Outbyte('f');
            Outbyte('a');
            Outbyte('l');
            Outbyte('s');
            Outbyte('e');
        }
    }
}

Atomic::Spinlock WriteLock{};

auto dbg::print(const char* format, ...) -> void
{
    Threading::AutoLock Lock(&WriteLock);

    va_list args;
    va_start(args, format);

    while (format[0])
    {
        if (format[0] == '%')
        {
            switch (format[1])
            {
            case '0':
                {
                    if (format[2] >= alphabet[0] && format[2] <= alphabet[0xF] && (format[3] == 'x' || format[3] == 'X'))
                    {
                        debug_print_hex(va_arg(args, ULONG32), format[2] - alphabet[0]);
                        format += 4;
                    }
                    else
                    {
                        format += 2;
                    }
                }
                continue;
            case 's':
                debug_print_string(va_arg(args, const char*));
                format += 2;
                continue;
            case 'd':
                debug_print_decimal(va_arg(args, int));
                format += 2;
                continue;
            case 'x':
            case 'X':
                debug_print_hex(va_arg(args, ULONG32), 1);
                format += 2;
                continue;
            case 'l':
                if (format[2] == 'l')
                {
                    switch (format[3])
                    {
                    case 'd':
                        debug_print_decimal(va_arg(args, ULONG64));
                        format += 4;
                        continue;
                    case 'x':
                        debug_print_hex(va_arg(args, ULONG64), 1);
                        format += 4;
                        continue;
                    }
                }
                break;
            case 'p':
                debug_print_hex(va_arg(args, ULONG64), INT_MAX);
                format += 2;
                continue;
            /*case 'b':
            case 'B':
                debug_print_bool(va_arg(args, bool), format[1] == 'B');
                format += 2;
                continue;*/
            default:
                format++;
                continue;
            }
        }

        Outbyte(format[0]);
        ++format;
    }
    va_end(args);

    new_line();
}

auto dbg::message(const char* msg) -> void
{
    Threading::AutoLock Lock(&WriteLock);

    while (msg[0])
    {
        Outbyte(msg[0]);
        ++msg;
    }
    Outbyte('\n');
    Outbyte('\r');
    Outbyte('\0');
}

auto dbg::new_line() -> void
{
    Outbyte('\n');
    Outbyte('\r');
    Outbyte('\0');
}

#undef Outbyte
#endif

enum class debug_mode : int
{
    disabled,
    security,
    trace,
    zydis,
    zydis_registers,
    zydis_memory_operations,
    zydis_errors,
    registers,
    ept_important,
    ept_detail,
    ept_detail_fatal,
    ept_violation,
    ept_install,
    ept_target,
    ept_execution_prevent,
    allocation,
    log_instruction,
    log_unhandled_instruction,
    native_emulator_build,
    native_emulator_jit,
    native_emulator_remapping,
    native_emulator_movs_,
    native_emulator_stos_,
    unhandled_registers,
    unhandled_registers_full,
    unhandled_fatal
};

#include <bitset>

constexpr std::bitset<128> operator|(std::bitset<128> lhs, debug_mode rhs)
{
    return lhs.set(static_cast<int>(rhs));
}

constexpr bool operator<(const std::bitset<128>& lhs, debug_mode rhs)
{
    return lhs.test(static_cast<int>(rhs));
}

#if USE_DEBUG_PRINTS
constexpr std::bitset<128> debug_level = std::bitset<128>() |
//debug_mode::trace |
//debug_mode::registers |
debug_mode::zydis |
debug_mode::zydis_errors |
//debug_mode::zydis_registers |
debug_mode::unhandled_registers |
debug_mode::unhandled_registers_full |
debug_mode::ept_important |
debug_mode::ept_install |
//debug_mode::ept_violation | debug_mode::ept_detail |
debug_mode::ept_detail_fatal |
debug_mode::ept_execution_prevent |
//debug_mode::native_emulator_movs_ |
//debug_mode::native_emulator_stos_ |
debug_mode::unhandled_fatal |
//debug_mode::native_emulator_build |
//debug_mode::native_emulator_remapping |
//debug_mode::log_instruction |
debug_mode::log_unhandled_instruction
//debug_mode::allocation
;


#define sp(expression) dbg::print("[%s:%d] %s: sp %s", __FILE__, __LINE__, __FUNCTION__, (expression))
#define hp(expression) dbg::print("[%s:%d] %s: hp 0x%p", __FILE__, __LINE__, __FUNCTION__, (expression))
#define dp(expression) dbg::print("[%s:%d] %s: dp %d", __FILE__, __LINE__, __FUNCTION__, (expression))
#define msg(expression) dbg::print("[%s:%d] %s: msg %s", __FILE__, __LINE__, __FUNCTION__, (expression))
#define trace_fmt(format, ...) dbg::print("[%s:%d:%s] "format, __FILE__, __LINE__, __FUNCTION__, __VA_ARGS__)
#define LOG(...) dbg::print(__VA_ARGS__)
#define new_ln() dbg::new_line()

#else

constexpr debug_mode debug_level = debug_mode::disabled;
#define sp(expression) {}
#define hp(expression) {}
#define dp(expression) {}
#define msg(expression) {}
#define trace_fmt(format, ...) {}
#define LOG(...) {}
#define new_ln() {}

#endif


#endif