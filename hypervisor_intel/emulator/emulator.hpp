#include <array>
#include <crt/crt.hpp>

//#define ZYDIS_STATIC_BUILD
//#define ZYDIS_MINIMAL_MODE
//#define ZYAN_NO_LIBC

#pragma comment(lib, "Zycore.lib")
#pragma comment(lib, "Zydis.lib")
#include <other_inc/zydis/Zydis/Zydis.h>

#include "./emulator_utils.hpp"

#define TERMINATE_PROCESS() FastKill(__LINE__)

inline bool zy_mem_op_wrapper(const u64 Address, const u64 TranslatedAddress, const pb Buffer, const u32 Size, const bool Write, u64 DirBase = GetGuestCr3())
{
    if (!Write)
    {
        if (TranslatedAddress == NULL)
        {
            if (!read_guest_va_arr(DirBase, Address, Buffer, Size))
            {
                trace_fmt("read_guest_va_arr failed");

                TERMINATE_PROCESS();
            }
        }
        else
        {
            __memcpy(Buffer, reinterpret_cast<pv>(TranslatedAddress), Size);
        }
    }
    else
    {
        if (TranslatedAddress == NULL)
        {
            if (!write_guest_va_arr(DirBase, Address, Buffer, Size))
            {
                trace_fmt("write_guest_va_arr failed");

                TERMINATE_PROCESS();
            }
        }
        else
        {
            __memcpy(reinterpret_cast<pv>(TranslatedAddress), Buffer, Size);
        }
    }

    return true;
}

inline bool zy_mem_op(
    const u64 Address,
    const pb Buffer,
    const u32 Size,
    const bool Write,
    const EptHookEntryBase* Entry)
{
    for (u32 Index = 0; Index < Size; Index++)
    {
        const u64 SrcAddress = Address + Index;
        const auto TranslatedAddress = GetRemappedEntryVirtualAddress(SrcAddress, Entry);

        if constexpr (debug_level < debug_mode::zydis_memory_operations)
        {
            if (TranslatedAddress)
            {
                LOG("vm op: va:%p transVA:%p\n", SrcAddress, TranslatedAddress);
            }
        }

        zy_mem_op_wrapper(SrcAddress, TranslatedAddress, Buffer, 1, Write);
    }

    return true;
}

//main utils
struct zy_reg_val
{
    union
    {
        xmm_ _xmm{};

        u64 _u64;
        u32 _u32;
        u16 _u16;
        u8 _u8;

        i64 _i64;
        i32 _i32;
        i16 _i16;
        i8 _i8;
    };

    zy_reg_val()
    {
    }

    explicit zy_reg_val(xmm_ value) : _xmm(value)
    {
    }

    explicit zy_reg_val(u64 value) : _u64(value)
    {
    }

    explicit zy_reg_val(u32 value) : _u32(value)
    {
    }

    explicit zy_reg_val(u16 value) : _u8(value)
    {
    }

    explicit zy_reg_val(i64 value) : _i64(value)
    {
    }

    explicit zy_reg_val(i32 value) : _i32(value)
    {
    }

    explicit zy_reg_val(i16 value) : _i16(value)
    {
    }

    explicit zy_reg_val(i8 value) : _i8(value)
    {
    }

    static zy_reg_val from_u64(const u64 value)
    {
        zy_reg_val ret;
        ret._u64 = value;
        return ret;
    }
};

class RegistryInfo
{
public:
    pb ptr = nullptr;
    u8 size = 0;

    constexpr RegistryInfo() = default;
    constexpr RegistryInfo(
        const pv address_to_reg,
        const u8 size_of_reg) : ptr(static_cast<pb>(address_to_reg)), size(size_of_reg)
    {
    }
};

constexpr RegistryInfo RegistryInfoNone = RegistryInfo();

struct RemapRegister
{
    ZyanU64 Value = 0;
    ZyanU64* Register = nullptr;
};

class RemapRegisterCompare
{
    ZydisRegister Register_;

public:
    explicit RemapRegisterCompare(ZydisRegister Register) : Register_(Register)
    {
    }

    explicit RemapRegisterCompare(int Register) : Register_(static_cast<ZydisRegister>(Register))
    {
    }

    bool operator()(const ZydisRegister Register) const
    {
        return Register_ == Register;
    }

    bool operator()(const ZydisEncoderOperand& op) const
    {
        switch (op.type)
        {
        case ZYDIS_OPERAND_TYPE_REGISTER:
            return Register_ == op.reg.value;
        case ZYDIS_OPERAND_TYPE_MEMORY:
            return Register_ == op.mem.base || Register_ == op.mem.index;
        default:
            return false;
        }
    }
};

class FEmulatorContext
{
public:
    EptHookEntryBase* CurrentEntry;
    VM_GUEST_CONTEXT* cpu_ctx;
    ZydisDecoder* decoder;
    ZydisDecodedInstruction instr{};
    ZydisDecodedOperand ops[ZYDIS_MAX_OPERAND_COUNT]{};
    bool disable_logger = false;

    explicit FEmulatorContext(VM_GUEST_CONTEXT* Context, ZydisDecoder* Decoder, EptHookEntryBase* Entry) : CurrentEntry(Entry), cpu_ctx(Context), decoder(Decoder)
    {
    }

    //
    bool DecodeInstruction(const pv InstructionBuffer, const u32 InstructionLength)
    {
        return ZYAN_SUCCESS(ZydisDecoderDecodeFull(decoder, InstructionBuffer, InstructionLength, &instr, ops, ZYDIS_MAX_OPERAND_COUNT, 0));
    }

    bool CreateEncoderRequest(ZydisEncoderRequest* EncoderRequest) const
    {
        return ZYAN_SUCCESS(
            ZydisEncoderDecodedInstructionToEncoderRequest(&instr, ops, instr.operand_count_visible, EncoderRequest));
    }

    //operands
    inl ZydisDecodedOperand* GetOperand(const int Index)
    {
        return &ops[Index];
    }

    inl ZydisDecodedOperand* ReadOperand()
    {
        for (ZyanU8 OperandIndex = 0; OperandIndex < instr.operand_count; OperandIndex++)
        {
            if (ops[OperandIndex].actions & ZYDIS_OPERAND_ACTION_READ)
            {
                return &ops[OperandIndex];
            }
        }

        return nullptr;
    }

    inl ZydisDecodedOperand* WriteOperand()
    {
        for (ZyanU8 OperandIndex = 0; OperandIndex < instr.operand_count; OperandIndex++)
        {
            if (ops[OperandIndex].actions & ZYDIS_OPERAND_ACTION_WRITE)
            {
                return &ops[OperandIndex];
            }
        }
        return nullptr;
    }

    inl ZydisDecodedOperand* ExplicitOperand(const int ExplicitOperandIndex)
    {
        for (ZyanU8 OperandIndex = 0, ExplicitIndex = 0; OperandIndex < instr.operand_count; OperandIndex++)
        {
            if (ops[OperandIndex].visibility == ZYDIS_OPERAND_VISIBILITY_EXPLICIT)
            {
                if (ExplicitIndex++ == ExplicitOperandIndex)
                {
                    return &ops[OperandIndex];
                }
            }
        }

        return nullptr;
    }

    //registers
    noinl RegistryInfo GetRegisterInfo(const ZydisRegister Register) const
    {
        const auto cpu_cvm = cpu_ctx->vm;
        switch (Register)
        {
        case ZYDIS_REGISTER_NONE: return RegistryInfoNone;
        case ZYDIS_REGISTER_RAX: return { &cpu_cvm->rax, 8 };
        case ZYDIS_REGISTER_RCX: return { &cpu_cvm->rcx, 8 };
        case ZYDIS_REGISTER_RDX: return { &cpu_cvm->rdx, 8 };
        case ZYDIS_REGISTER_RBX: return { &cpu_cvm->rbx, 8 };
        case ZYDIS_REGISTER_RSP: return { &cpu_ctx->rsp, 8 };
        case ZYDIS_REGISTER_RBP: return { &cpu_cvm->rbp, 8 };
        case ZYDIS_REGISTER_RSI: return { &cpu_cvm->rsi, 8 };
        case ZYDIS_REGISTER_RDI: return { &cpu_cvm->rdi, 8 };
        case ZYDIS_REGISTER_R8: return { &cpu_cvm->r8, 8 };
        case ZYDIS_REGISTER_R9: return { &cpu_cvm->r9, 8 };
        case ZYDIS_REGISTER_R10: return { &cpu_cvm->r10, 8 };
        case ZYDIS_REGISTER_R11: return { &cpu_cvm->r11, 8 };
        case ZYDIS_REGISTER_R12: return { &cpu_cvm->r12, 8 };
        case ZYDIS_REGISTER_R13: return { &cpu_cvm->r13, 8 };
        case ZYDIS_REGISTER_R14: return { &cpu_cvm->r14, 8 };
        case ZYDIS_REGISTER_R15: return { &cpu_cvm->r15, 8 };

        case ZYDIS_REGISTER_EAX: return { &cpu_cvm->rax, 4 };
        case ZYDIS_REGISTER_ECX: return { &cpu_cvm->rcx, 4 };
        case ZYDIS_REGISTER_EDX: return { &cpu_cvm->rdx, 4 };
        case ZYDIS_REGISTER_EBX: return { &cpu_cvm->rbx, 4 };
        case ZYDIS_REGISTER_ESP: return { &cpu_ctx->rsp, 4 };
        case ZYDIS_REGISTER_EBP: return { &cpu_cvm->rbp, 4 };
        case ZYDIS_REGISTER_ESI: return { &cpu_cvm->rsi, 4 };
        case ZYDIS_REGISTER_EDI: return { &cpu_cvm->rdi, 4 };
        case ZYDIS_REGISTER_R8D: return { &cpu_cvm->r8, 4 };
        case ZYDIS_REGISTER_R9D: return { &cpu_cvm->r9, 4 };
        case ZYDIS_REGISTER_R10D: return { &cpu_cvm->r10, 4 };
        case ZYDIS_REGISTER_R11D: return { &cpu_cvm->r11, 4 };
        case ZYDIS_REGISTER_R12D: return { &cpu_cvm->r12, 4 };
        case ZYDIS_REGISTER_R13D: return { &cpu_cvm->r13, 4 };
        case ZYDIS_REGISTER_R14D: return { &cpu_cvm->r14, 4 };
        case ZYDIS_REGISTER_R15D: return { &cpu_cvm->r15, 4 };

        case ZYDIS_REGISTER_AX: return { &cpu_cvm->rax, 2 };
        case ZYDIS_REGISTER_CX: return { &cpu_cvm->rcx, 2 };
        case ZYDIS_REGISTER_DX: return { &cpu_cvm->rdx, 2 };
        case ZYDIS_REGISTER_BX: return { &cpu_cvm->rbx, 2 };
        case ZYDIS_REGISTER_SP: return { &cpu_ctx->rsp, 2 };
        case ZYDIS_REGISTER_BP: return { &cpu_cvm->rbp, 2 };
        case ZYDIS_REGISTER_SI: return { &cpu_cvm->rsi, 2 };
        case ZYDIS_REGISTER_DI: return { &cpu_cvm->rdi, 2 };
        case ZYDIS_REGISTER_R8W: return { &cpu_cvm->r8, 2 };
        case ZYDIS_REGISTER_R9W: return { &cpu_cvm->r9, 2 };
        case ZYDIS_REGISTER_R10W: return { &cpu_cvm->r10, 2 };
        case ZYDIS_REGISTER_R11W: return { &cpu_cvm->r11, 2 };
        case ZYDIS_REGISTER_R12W: return { &cpu_cvm->r12, 2 };
        case ZYDIS_REGISTER_R13W: return { &cpu_cvm->r13, 2 };
        case ZYDIS_REGISTER_R14W: return { &cpu_cvm->r14, 2 };
        case ZYDIS_REGISTER_R15W: return { &cpu_cvm->r15, 2 };
        case ZYDIS_REGISTER_AH: return { &reinterpret_cast<pb>(&cpu_cvm->rax)[1], 1 };
        case ZYDIS_REGISTER_CH: return { &reinterpret_cast<pb>(&cpu_cvm->rcx)[1], 1 };
        case ZYDIS_REGISTER_DH: return { &reinterpret_cast<pb>(&cpu_cvm->rdx)[1], 1 };
        case ZYDIS_REGISTER_BH: return { &reinterpret_cast<pb>(&cpu_cvm->rbx)[1], 1 };
        case ZYDIS_REGISTER_AL: return { &cpu_cvm->rax, 1 };
        case ZYDIS_REGISTER_CL: return { &cpu_cvm->rcx, 1 };
        case ZYDIS_REGISTER_DL: return { &cpu_cvm->rdx, 1 };
        case ZYDIS_REGISTER_BL: return { &cpu_cvm->rbx, 1 };
        case ZYDIS_REGISTER_SPL: return { &cpu_ctx->rsp, 1 };
        case ZYDIS_REGISTER_BPL: return { &cpu_cvm->rbp, 1 };
        case ZYDIS_REGISTER_SIL: return { &cpu_cvm->rsi, 1 };
        case ZYDIS_REGISTER_DIL: return { &cpu_cvm->rdi, 1 };
        case ZYDIS_REGISTER_R8B: return { &cpu_cvm->r8, 1 };
        case ZYDIS_REGISTER_R9B: return { &cpu_cvm->r9, 1 };
        case ZYDIS_REGISTER_R10B: return { &cpu_cvm->r10, 1 };
        case ZYDIS_REGISTER_R11B: return { &cpu_cvm->r11, 1 };
        case ZYDIS_REGISTER_R12B: return { &cpu_cvm->r12, 1 };
        case ZYDIS_REGISTER_R13B: return { &cpu_cvm->r13, 1 };
        case ZYDIS_REGISTER_R14B: return { &cpu_cvm->r14, 1 };
        case ZYDIS_REGISTER_R15B: return { &cpu_cvm->r15, 1 };
        case ZYDIS_REGISTER_XMM0: return { &cpu_cvm->xmm0, 16 };
        case ZYDIS_REGISTER_XMM1: return { &cpu_cvm->xmm1, 16 };
        case ZYDIS_REGISTER_XMM2: return { &cpu_cvm->xmm2, 16 };
        case ZYDIS_REGISTER_XMM3: return { &cpu_cvm->xmm3, 16 };
        case ZYDIS_REGISTER_XMM4: return { &cpu_cvm->xmm4, 16 };
        case ZYDIS_REGISTER_XMM5: return { &cpu_cvm->xmm5, 16 };
        case ZYDIS_REGISTER_XMM6: return { &cpu_ctx->xmm->_6, 16 };
        case ZYDIS_REGISTER_XMM7: return { &cpu_ctx->xmm->_7, 16 };
        case ZYDIS_REGISTER_XMM8: return { &cpu_ctx->xmm->_8, 16 };
        case ZYDIS_REGISTER_XMM9: return { &cpu_ctx->xmm->_9, 16 };
        case ZYDIS_REGISTER_XMM10: return { &cpu_ctx->xmm->_10, 16 };
        case ZYDIS_REGISTER_XMM11: return { &cpu_ctx->xmm->_11, 16 };
        case ZYDIS_REGISTER_XMM12: return { &cpu_ctx->xmm->_12, 16 };
        case ZYDIS_REGISTER_XMM13: return { &cpu_ctx->xmm->_13, 16 };
        case ZYDIS_REGISTER_XMM14: return { &cpu_ctx->xmm->_14, 16 };
        case ZYDIS_REGISTER_XMM15: return { &cpu_ctx->xmm->_15, 16 };
        case ZYDIS_REGISTER_EFLAGS: return { &cpu_ctx->r_flags, 4 };
        case ZYDIS_REGISTER_RFLAGS: return { &cpu_ctx->r_flags, 8 };
        case ZYDIS_REGISTER_EIP: return { &cpu_ctx->rip, 4 };
        case ZYDIS_REGISTER_RIP: return { &cpu_ctx->rip, 8 };
        default:
        {
            if constexpr (debug_level < debug_mode::zydis_registers)
            {
                if (!disable_logger)
                    trace_fmt("failed resolving register ptr %d", Register);
            }

            return RegistryInfoNone;
        }
        }
    }

    noinl std::pair<zy_reg_val, bool> ReadRegister(const ZydisRegister Register, const int Size) const
    {
        zy_reg_val reg_data{};

        //translate zy_reg -> cpu regs
        const auto reg_info = GetRegisterInfo(Register);
        if (!reg_info.ptr)
        {
            return { reg_data, false };
        }

        //read reg val
        __memcpy(&reg_data, reg_info.ptr, Size);

        //rip addressing fix
        if (Register == ZYDIS_REGISTER_RIP)
        {
            reg_data._u64 += instr.length;
        }

        return { reg_data, true };
    }

    [[nodiscard]] bool WriteRegister(const ZydisRegister Register, const zy_reg_val& ValueData, const int Size) const
    {
        //translate zy_reg -> cpu regs
        const auto RegInfo = GetRegisterInfo(Register);
        if (!RegInfo.ptr)
        {
            return false;
        }

        if (!Size)
        {
            trace_fmt("SIZE CANT BE NULL!!!");
        }

        //write reg val
        __memcpy(RegInfo.ptr, const_cast<u64*>(&ValueData._xmm.low), Size);

        return true;
    }

    //memory
    [[nodiscard]] ZyanU64 GetMemoryPtr(const ZydisDecodedOperandMem& MemoryOperand) const
    {
        ZyanU64 mem_ptr =
            MemoryOperand.base != ZYDIS_REGISTER_NONE ?
            ReadRegister(MemoryOperand.base, 8).first._u64 : 0;

        //add index val
        if (MemoryOperand.scale)
        {
            mem_ptr += ReadRegister(MemoryOperand.index, 8).first._u64 * MemoryOperand.scale;
        }

        //add offset
        if (MemoryOperand.disp.has_displacement)
        {
            mem_ptr += MemoryOperand.disp.value;
        }

        return mem_ptr;
    }

    //operands
    std::pair<zy_reg_val, bool> ReadOperand(const ZydisDecodedOperand* Operand, int Size = -1) const
    {
        zy_reg_val RegData{};

        if (Size == -1)
        {
            Size = Operand->size / 8;
        }

        //read register value
        if (Operand->type == ZYDIS_OPERAND_TYPE_REGISTER)
        {
            auto ret = ReadRegister(Operand->reg.value, Size);
            if constexpr (debug_level < debug_mode::zydis_registers)
            {
                if (!disable_logger)
                    LOG("read: ZYDIS_OPERAND_TYPE_REGISTER %d %p\n", Operand->reg.value, ret.first._u64);
            }
            return ret;
        }

        //read immedate value
        if (Operand->type == ZYDIS_OPERAND_TYPE_IMMEDIATE)
        {
            const u64 rip_next = cpu_ctx->rip + instr.length;

            //signed
            if (Operand->imm.is_signed)
            {
                RegData._i64 = Operand->imm.value.s;
                if (Operand->imm.is_relative)
                {
                    RegData._i64 += rip_next;
                }
            }

            //unsigned
            else
            {
                RegData._u64 = Operand->imm.value.u;
                if (Operand->imm.is_relative)
                {
                    RegData._u64 += rip_next;
                }
            }

            if constexpr (debug_level < debug_mode::zydis_registers)
            {
                if (!disable_logger)
                    LOG("read: ZYDIS_OPERAND_TYPE_IMMEDIATE %p\n", RegData._u64);
            }
        }

        //read memory value
        else if (Operand->type == ZYDIS_OPERAND_TYPE_MEMORY)
        {
            //calc memory ptr
            const auto mem_ptr = GetMemoryPtr(Operand->mem);

            //error ://
            if (!mem_ptr)
            {
                return { RegData, false };
            }

            //read mem
            zy_mem_op(mem_ptr, &RegData._u8, Size, false, CurrentEntry);

            if constexpr (debug_level < debug_mode::zydis_registers)
            {
                if (!disable_logger)
                    LOG("read: ZYDIS_OPERAND_TYPE_MEMORY %p %p\n", mem_ptr, RegData._u64);
            }
        }
        else
        {
            if constexpr (debug_level < debug_mode::unhandled_fatal)
            {
                if (!disable_logger)
                    trace_fmt("unhandled");
            }

            return { RegData, false };
        }

        //success!
        return { RegData, true };
    }

    bool WriteOperand(const ZydisDecodedOperand* Operand, const zy_reg_val& ValueData, int Size = -1) const
    {
        if (Size == -1)
        {
            Size = Operand->size / 8;
        }

        //read register value
        if (Operand->type == ZYDIS_OPERAND_TYPE_REGISTER)
        {
            const auto ret = WriteRegister(Operand->reg.value, ValueData, Size);

            if constexpr (debug_level < debug_mode::zydis_registers)
            {
                trace_fmt("write: ZYDIS_OPERAND_TYPE_REGISTER %d %p\n", Operand->reg.value, ValueData._u64);
            }

            return ret;
        }

        //read memory value
        if (Operand->type == ZYDIS_OPERAND_TYPE_MEMORY)
        {
            //calc memory ptr
            const auto mem_ptr = GetMemoryPtr(Operand->mem);

            //error ://
            if (!mem_ptr)
            {
                return false;
            }

            //write mem
            zy_mem_op(mem_ptr, const_cast<pb>(&ValueData._u8), Size, true, CurrentEntry);

            if constexpr (debug_level < debug_mode::zydis_registers)
            {
                if (!disable_logger)
                    LOG("write: ZYDIS_OPERAND_TYPE_MEMORY %p %p", mem_ptr, ValueData._u64);
            }
        }

        else
        {
            if constexpr (debug_level < debug_mode::unhandled_fatal)
            {
                if (!disable_logger)
                    trace_fmt("unhandled");
            }

            TERMINATE_PROCESS();

            return false;
        }

        //success!
        return true;
    }

    void SkipInstruction() const
    {
        cpu_ctx->rip += instr.length;
    }
};

naked noinl void EmulatorVirtualMachine([[maybe_unused]] VM_GUEST_CONTEXT* ctx, [[maybe_unused]] pv buff)
{
    __asm
    {
        //alloc stack
        sub rsp, 0x198

        //save int reg (CALL)
        mov[rsp + 0x0], r10
        mov[rsp + 0x8], r11
        mov[rsp + 0x10], r12
        mov[rsp + 0x18], r13
        mov[rsp + 0x20], r14
        mov[rsp + 0x28], r15
        mov[rsp + 0x30], rdi
        mov[rsp + 0x38], rsi
        mov[rsp + 0x40], rbx
        mov[rsp + 0x48], rbp

        //save call ptr
        mov[rsp + 0x170], rdx

        //save ctx ptr (CALL)
        mov[rsp + 0x58], rcx

        //save xmm regs (CALL)
        movups[rsp + 0x60], xmm6
        movups[rsp + 0x70], xmm7
        movups[rsp + 0x80], xmm8
        movups[rsp + 0x90], xmm9
        movups[rsp + 0x100], xmm10
        movups[rsp + 0x120], xmm11
        movups[rsp + 0x130], xmm12
        movups[rsp + 0x140], xmm13
        movups[rsp + 0x150], xmm14
        movups[rsp + 0x160], xmm15

        //load xmm regs (CTX)
        mov r15, [rcx]VM_GUEST_CONTEXT.xmm
        movups xmm6, [r15]VM_CONTEXT_XMM._6
        movups xmm7, [r15]VM_CONTEXT_XMM._7
        movups xmm8, [r15]VM_CONTEXT_XMM._8
        movups xmm9, [r15]VM_CONTEXT_XMM._9
        movups xmm10, [r15]VM_CONTEXT_XMM._10
        movups xmm11, [r15]VM_CONTEXT_XMM._11
        movups xmm12, [r15]VM_CONTEXT_XMM._12
        movups xmm13, [r15]VM_CONTEXT_XMM._13
        movups xmm14, [r15]VM_CONTEXT_XMM._14
        movups xmm15, [r15]VM_CONTEXT_XMM._15

        mov r15, [rcx]VM_GUEST_CONTEXT.vm
        movups xmm0, [r15]VM_CONTEXT.xmm0
        movups xmm1, [r15]VM_CONTEXT.xmm1
        movups xmm2, [r15]VM_CONTEXT.xmm2
        movups xmm3, [r15]VM_CONTEXT.xmm3
        movups xmm4, [r15]VM_CONTEXT.xmm4
        movups xmm5, [r15]VM_CONTEXT.xmm5

        //load flags (CTX)
        mov ax, word ptr[rcx]VM_GUEST_CONTEXT.r_flags
        push ax
        popfw

        //load int regs (CTX)
        mov Rax, [r15]VM_CONTEXT.rax
        mov Rcx, [r15]VM_CONTEXT.rcx
        mov Rdx, [r15]VM_CONTEXT.rdx
        mov Rbx, [r15]VM_CONTEXT.rbx
        mov Rbp, [r15]VM_CONTEXT.rbp
        mov Rsi, [r15]VM_CONTEXT.rsi
        mov Rdi, [r15]VM_CONTEXT.rdi
        mov R8, [r15]VM_CONTEXT.r8
        mov R9, [r15]VM_CONTEXT.r9
        mov R10, [r15]VM_CONTEXT.r10
        mov R11, [r15]VM_CONTEXT.r11
        mov R12, [r15]VM_CONTEXT.r12
        mov R13, [r15]VM_CONTEXT.r13
        mov R14, [r15]VM_CONTEXT.r14
        mov R15, [r15]VM_CONTEXT.r15


        //call instr bytes
        call qword ptr[rsp + 0x170]

        //save int reg (CTX)
        push rcx //save call ctx RCX

        mov rcx, [rsp + 0x60]
        mov rcx, [rcx]VM_GUEST_CONTEXT.xmm
        movups[rcx]VM_CONTEXT_XMM._6, xmm6
        movups[rcx]VM_CONTEXT_XMM._7, xmm7
        movups[rcx]VM_CONTEXT_XMM._8, xmm8
        movups[rcx]VM_CONTEXT_XMM._9, xmm9
        movups[rcx]VM_CONTEXT_XMM._10, xmm10
        movups[rcx]VM_CONTEXT_XMM._11, xmm11
        movups[rcx]VM_CONTEXT_XMM._12, xmm12
        movups[rcx]VM_CONTEXT_XMM._13, xmm13
        movups[rcx]VM_CONTEXT_XMM._14, xmm14
        movups[rcx]VM_CONTEXT_XMM._15, xmm15

        mov rcx, [rsp + 0x60]
        mov rcx, [rcx]VM_GUEST_CONTEXT.vm
        mov[rcx]VM_CONTEXT.rax, rax
        mov[rcx]VM_CONTEXT.rdx, rdx
        mov[rcx]VM_CONTEXT.rbx, rbx
        mov[rcx]VM_CONTEXT.rbp, rbp
        mov[rcx]VM_CONTEXT.rsi, rsi
        mov[rcx]VM_CONTEXT.rdi, rdi
        mov[rcx]VM_CONTEXT.r8, r8
        mov[rcx]VM_CONTEXT.r9, r9
        mov[rcx]VM_CONTEXT.r10, r10
        mov[rcx]VM_CONTEXT.r11, r11
        mov[rcx]VM_CONTEXT.r12, r12
        mov[rcx]VM_CONTEXT.r13, r13
        mov[rcx]VM_CONTEXT.r14, r14
        mov[rcx]VM_CONTEXT.r15, r15
        pop rax //load call ctx RCX
        mov[rcx]VM_CONTEXT.rcx, rax
        mov r15, [rsp + 0x58]

        //save flags (CTX)
        pushfw
        xor eax, eax
        pop ax
        mov word ptr[r15]VM_GUEST_CONTEXT.r_flags, ax

        //save xmm regs (CTX)
        movups[rcx]VM_CONTEXT.xmm0, xmm0
        movups[rcx]VM_CONTEXT.xmm1, xmm1
        movups[rcx]VM_CONTEXT.xmm2, xmm2
        movups[rcx]VM_CONTEXT.xmm3, xmm3
        movups[rcx]VM_CONTEXT.xmm4, xmm4
        movups[rcx]VM_CONTEXT.xmm5, xmm5

        //load int regs (CALL)
        mov r10, [rsp + 0x0]
        mov r11, [rsp + 0x8]
        mov r12, [rsp + 0x10]
        mov r13, [rsp + 0x18]
        mov r14, [rsp + 0x20]
        mov r15, [rsp + 0x28]
        mov rdi, [rsp + 0x30]
        mov rsi, [rsp + 0x38]
        mov rbx, [rsp + 0x40]
        mov rbp, [rsp + 0x48]

        //load flags (CALL)
        /*mov ax, word ptr [rsp + 0x50]
        push ax
        popfw*/

        //load xmm regs (CALL)
        movups xmm6, [rsp + 0x60]
        movups xmm7, [rsp + 0x70]
        movups xmm8, [rsp + 0x80]
        movups xmm9, [rsp + 0x90]
        movups xmm10, [rsp + 0x100]
        movups xmm11, [rsp + 0x120]
        movups xmm12, [rsp + 0x130]
        movups xmm13, [rsp + 0x140]
        movups xmm14, [rsp + 0x150]
        movups xmm15, [rsp + 0x160]

        //cleanup
        add rsp, 0x198
        ret
    }
}


inl bool HasMemoryRegisterToHandle(const FIntelCoreData* CoreState, const FEmulatorContext* Context, bool& ScopeMode)
{
    for (ZyanU8 OperandNumber = 0; OperandNumber < Context->instr.operand_count; OperandNumber++)
    {
        if (const auto& Operand = Context->ops[OperandNumber]; Operand.type == ZYDIS_OPERAND_TYPE_MEMORY)
        {
            const auto MemOpAbs = Context->GetMemoryPtr(Operand.mem);
            const auto MemOpAbsEnd = MemOpAbs + ((Operand.size - 8) / 8);

            const auto Entry = EptHookEntry::Find(MemOpAbs, CoreState);
            if (Entry && Entry->Equal(MemOpAbsEnd))
            {
                return true;
            }

            if (Entry || EptHookEntry::Find(MemOpAbsEnd, CoreState))
            {
                ScopeMode = true;
                return true;
            }
        }
    }

    return false;
};

noinl bool NativeVM(FIntelCoreData* CoreState, const FEmulatorContext* LocalContext)
{
    const auto cpu_ctx = LocalContext->cpu_ctx;

    bool ScopeMode = false;
    if (!HasMemoryRegisterToHandle(CoreState, LocalContext, ScopeMode))
    {
        if constexpr (debug_level < debug_mode::unhandled_registers)
        {
            if (LocalContext->disable_logger)
                return false;

            new_ln();

            trace_fmt("MEMORY OP NOT RESOLVED");

            new_ln();

            for (ZyanU8 i = 0; i < LocalContext->instr.operand_count; i++)
            {
                const auto& op = LocalContext->ops[i];

                auto op_types = "UNUSED\0REGISTER\0MEMORY\0POINTER\0IMMEDIATE";

                auto items_single_string_getter_ = [](const char* data, const int idx) -> const char*
                {
                    int items_count = 0;
                    const char* p = data;
                    while (*p)
                    {
                        if (idx == items_count)
                            break;
                        p += __strlen(p) + 1;
                        items_count++;
                    }
                    return p;
                };

                const auto ptr = LocalContext->GetMemoryPtr(op.mem);
                LOG("operand[%d] type: %s, abs: %p ept: %p, sz: %d, elsz: %d",
                    i,
                    items_single_string_getter_(op_types, op.type),
                    ptr,
                    GetRemappedEntryVirtualAddress(ptr, CoreState->CurrentEptEntry),
                    op.size,
                    op.element_size,
                    op.attributes);
            }

            new_ln();
        }
        return false;
    }

    if constexpr (debug_level < debug_mode::native_emulator_build)
    {
        trace_fmt("rebuiling instruction rip based");
    }

    ZydisEncoderRequest EncoderRequest;
    if (!LocalContext->CreateEncoderRequest(&EncoderRequest))
    {
        if constexpr (debug_level < debug_mode::zydis_errors)
        {
            trace_fmt("ZydisEncoderDecodedInstructionToEncoderRequest failed");
        }

        return false;
    }

    stl::fixed_queue<zy_reg_val, 3> StackValueRegister = {};
    stl::fixed_queue<ZydisRegister, 3> FreeRegisters = {};
    stl::fixed_queue<RemapRegister, 3> UsedRegisterQueue = {};

    for (int RegIndex = ZYDIS_REGISTER_R15; RegIndex != ZYDIS_REGISTER_RAX; --RegIndex)
    {
        if (std::ranges::find_if(FreeRegisters, RemapRegisterCompare(RegIndex)) != FreeRegisters.end())
            continue;

        if (std::ranges::find_if(
            &EncoderRequest.operands[0],
            &EncoderRequest.operands[EncoderRequest.operand_count],
            RemapRegisterCompare(RegIndex)) != &EncoderRequest.operands[EncoderRequest.operand_count])
            continue;

        FreeRegisters.push(static_cast<ZydisRegister>(RegIndex));
    }
    
    for (ZyanU8 EncoderOperandIndex = 0; EncoderOperandIndex < EncoderRequest.operand_count; EncoderOperandIndex++)
    {
        if (EncoderRequest.operands[EncoderOperandIndex].type == ZYDIS_OPERAND_TYPE_MEMORY)
        {
            bool ShouldChange = false;
            ZyanU64 NewAddress = 0;
            for (size_t DecoderOperandIndex = 0;
                DecoderOperandIndex < LocalContext->instr.operand_count && !ShouldChange;
                DecoderOperandIndex++)
            {
                const auto& op = LocalContext->ops[DecoderOperandIndex];
                if (op.type == ZYDIS_OPERAND_TYPE_MEMORY &&
                    op.mem.base == EncoderRequest.operands[EncoderOperandIndex].mem.base &&
                    op.mem.disp.value == EncoderRequest.operands[EncoderOperandIndex].mem.displacement &&
                    op.mem.scale == EncoderRequest.operands[EncoderOperandIndex].mem.scale &&
                    op.mem.index == EncoderRequest.operands[EncoderOperandIndex].mem.index)
                {
                    if (ScopeMode)
                    {
                        auto [Value, Handled] = LocalContext->ReadOperand(&op, -1);
                        if (!Handled)
                            return false;

                        StackValueRegister.push(Value);
                        NewAddress = reinterpret_cast<u64>(&StackValueRegister.back()._u64);
                        ShouldChange = true;
                        break;
                    }

                    const auto VirtualAddress = LocalContext->GetMemoryPtr(op.mem);
                    if (const auto Entry = EptHookEntry::Find(VirtualAddress, CoreState))
                    {
                        NewAddress = Entry->Map(VirtualAddress, CoreState);
                        ShouldChange = true;
                        break;
                    }
                }
            }

            if (ShouldChange)
            {
                const auto Register = FreeRegisters.dequeue();

                UsedRegisterQueue.push({
                    .Value = NewAddress,
                    .Register = reinterpret_cast<ZyanU64*>(LocalContext->GetRegisterInfo(Register).ptr)
                    });

                EncoderRequest.operands[EncoderOperandIndex].mem.base = Register;
                EncoderRequest.operands[EncoderOperandIndex].mem.displacement = 0;
                EncoderRequest.operands[EncoderOperandIndex].mem.index = ZYDIS_REGISTER_NONE;
                EncoderRequest.operands[EncoderOperandIndex].mem.scale = 0;
            }
        }
    }

    
    ZyanUSize NewInstructionSize = 16;
    if (!ZYAN_SUCCESS(ZydisEncoderEncodeInstruction(&EncoderRequest, CoreState->NativeEmulatorInstruction, &NewInstructionSize)))
    {
        if constexpr (debug_level < debug_mode::zydis_errors)
        {
            trace_fmt("ZydisEncoderEncodeInstruction failed");
            TERMINATE_PROCESS();
        }
        return false;
    }

    CoreState->NativeEmulatorInstruction[NewInstructionSize] = 0xC3;

    if constexpr (debug_level < debug_mode::native_emulator_jit)
    {
        DbgPrintInstruction("Jit instruction", CoreState->NativeEmulatorInstruction, NewInstructionSize);
    }

    for (auto& [Value, Register] : UsedRegisterQueue)
    {
        const auto OldValue = *Register;
        *Register = Value;
        Value = OldValue;
    }

    //run instr
    EmulatorVirtualMachine(cpu_ctx, CoreState->NativeEmulatorInstruction);

    for (auto& [Value, Register] : UsedRegisterQueue)
    {
        *Register = Value;
    }

    return true;
}

#include "instructions/instructions.hpp"

//soft emu

noinl bool zy_emu_xchg(FEmulatorContext* ctx)
{
    auto op_left = ctx->GetOperand(0);
    auto op_right = ctx->GetOperand(1);

    auto [left_value, handled_left] = ctx->ReadOperand(op_left);
    if (!handled_left)
        return false;

    auto [right_value, right_left] = ctx->ReadOperand(op_right);
    if (!right_left)
        return false;

    ctx->WriteOperand(op_left, right_value, op_left->size / 8);
    ctx->WriteOperand(op_right, left_value, op_right->size / 8);
    ctx->SkipInstruction();
    return true;
}

noinl bool zy_emu_call(FEmulatorContext* ctx)
{
    auto func_op = ctx->ReadOperand();
    auto op_data = ctx->ReadOperand(func_op);
    if (!op_data.second)
        return false;

    ctx->cpu_ctx->rsp -= 8;
    *reinterpret_cast<u64*>(ctx->cpu_ctx->rsp) = ctx->cpu_ctx->rip + ctx->instr.length;
    ctx->cpu_ctx->rip = op_data.first._u64;
    return true;
}

noinl bool zy_emu_jmp(FEmulatorContext* ctx)
{
    auto func_op = ctx->ReadOperand();
    auto op_data = ctx->ReadOperand(func_op);
    if (!op_data.second)
        return false;

    ctx->cpu_ctx->rip = op_data.first._u64;
    return true;
}

noinl bool zy_emu_movs_(const FIntelCoreData* CoreData, const FEmulatorContext* EmulatorContext, const int NumReadBytesPerIteration = 1)
{
    auto ctx_vm = EmulatorContext->cpu_ctx->vm;
    auto& rdi = ctx_vm->rdi;
    auto& rsi = ctx_vm->rsi;

    uint64_t* count_left_ptr = nullptr;
    if (EmulatorContext->instr.attributes & ZYDIS_ATTRIB_HAS_REP)
    {
        count_left_ptr = &ctx_vm->rcx;
    }

    if constexpr (debug_level < debug_mode::native_emulator_movs_)
    {
        DbgPrintRegisters(EmulatorContext->cpu_ctx);
    }

    const auto direction_up = EmulatorContext->cpu_ctx->test(cpu_flags_direction_flag);

    if constexpr (debug_level < debug_mode::native_emulator_movs_)
    {
        const bool hasRep = EmulatorContext->instr.attributes & ZYDIS_ATTRIB_HAS_REP;

        trace_fmt("has_rep %d direction_up %d %d", static_cast<int>(hasRep), direction_up, NumReadBytesPerIteration);
    }

    if constexpr (debug_level < debug_mode::native_emulator_movs_)
    {
        new_ln();

        trace_fmt("movs_ rip: %p", EmulatorContext->cpu_ctx->rip);

        DbgPrintInstruction("Instruction", EmulatorContext->cpu_ctx->instruction, EmulatorContext->instr.length);
    }

    //const EptHookEntry* rdi_prev = nullptr;
    //const EptHookEntry* rsi_prev = nullptr;

    const auto DirBase = GetGuestCr3();
    const EptHookEntryBase* rdi_translated = nullptr;
    const EptHookEntryBase* rsi_translated = nullptr;

    u64 rdi_trans = 0, rsi_trans = 0;
    uint8_t buffer[8];

    while (!count_left_ptr || *count_left_ptr)
    {
        if (!rsi_translated || !rsi_translated->Equal(rsi))
            rsi_translated = EptHookEntry::Find(rsi, CoreData);

        if (!rdi_translated || !rdi_translated->Equal(rdi))
            rdi_translated = EptHookEntry::Find(rdi, CoreData);

        if (!rsi_translated && !rdi_translated)
            return count_left_ptr != nullptr;

        if (/*rsi_prev != rsi_translated &&*/ rsi_translated)
            rsi_trans = rsi_translated->Map(rsi, CoreData);
        else if (!rsi_translated)
            rsi_trans = 0;

        if (/*rdi_prev != rdi_translated &&*/ rdi_translated)
            rdi_trans = rdi_translated->Map(rdi, CoreData);
        else if (!rdi_translated)
            rdi_trans = 0;

        //rdi_prev = rdi_translated;
        //rsi_prev = rsi_translated;

        zy_mem_op_wrapper(
            rsi,
            rsi_trans,
            &buffer[0], NumReadBytesPerIteration, false, DirBase);

        zy_mem_op_wrapper(
            rdi,
            rdi_trans,
            &buffer[0], NumReadBytesPerIteration, true, DirBase);

        if (!direction_up)
        {
            rdi += NumReadBytesPerIteration;
            rsi += NumReadBytesPerIteration;
        }
        else
        {
            rdi -= NumReadBytesPerIteration;
            rsi -= NumReadBytesPerIteration;
        }

        if (!count_left_ptr)
            break;

        (*count_left_ptr)--;
    }

    EmulatorContext->SkipInstruction();

    return true;
}

noinl bool zy_emu_stos_(const FIntelCoreData* CoreData, FEmulatorContext* EmulatorContext, const int NumReadBytesPerIteration = 1)
{
    const auto op_rdi = EmulatorContext->GetOperand(0);

    auto [rax, handled] = EmulatorContext->ReadOperand(EmulatorContext->GetOperand(1));
    if (!handled)
    {
        return false;
    }

    uint64_t* count_left_ptr = nullptr;
    if (EmulatorContext->instr.attributes & ZYDIS_ATTRIB_HAS_REP)
    {
        const auto op_rcx = EmulatorContext->GetOperand(2);
        count_left_ptr = reinterpret_cast<uint64_t*>(EmulatorContext->GetRegisterInfo(op_rcx->reg.value).ptr);
        if (!count_left_ptr)
            return false;

        if (*count_left_ptr == NULL)
        {
            EmulatorContext->SkipInstruction();
            return true;
        }
    }

    auto rdi = EmulatorContext->GetMemoryPtr(op_rdi->mem);
    auto rdi_translated = EptHookEntry::Find(rdi);

    const auto direction_up = EmulatorContext->cpu_ctx->test(cpu_flags_direction_flag);

    if constexpr (debug_level < debug_mode::native_emulator_stos_)
    {
        const bool hasRep = EmulatorContext->instr.attributes & ZYDIS_ATTRIB_HAS_REP;

        trace_fmt("has_rep %d direction_up %d", static_cast<int>(hasRep), direction_up);
    }

    while (!count_left_ptr || *count_left_ptr)
    {
        zy_mem_op_wrapper(
            rdi,
            rdi_translated ? rdi_translated->Map(rdi, CoreData) : 0ui64,
            &rax._u8, NumReadBytesPerIteration, true);

        if (!direction_up)
        {
            rdi += NumReadBytesPerIteration;
        }
        else
        {
            rdi -= NumReadBytesPerIteration;
        }

        rdi_translated = EptHookEntry::Find(rdi);

        if (!count_left_ptr)
            break;

        (*count_left_ptr)--;
    }

    zy_reg_val new_reg;
    new_reg._u64 = rdi; //set rdi

    if (!EmulatorContext->WriteOperand(op_rdi, new_reg, 8))
        return false;

    EmulatorContext->SkipInstruction();

    if constexpr (debug_level < debug_mode::native_emulator_stos_)
    {
        new_ln();

        trace_fmt("sto_ rip: %p", EmulatorContext->cpu_ctx->rip);

        DbgPrintInstruction("Instruction", EmulatorContext->cpu_ctx->instruction, EmulatorContext->instr.length);
    }

    return true;
}

inline u64 IssolateEFlagsFromEmulator(std::bitset<64> Destination, const std::bitset<64> Source)
{
    Destination.set(cpu_flags_carry_flag, Source.test(cpu_flags_carry_flag));
    Destination.set(cpu_flags_parity_flag, Source.test(cpu_flags_parity_flag));
    Destination.set(cpu_flags_auxiliary_carry_flag, Source.test(cpu_flags_auxiliary_carry_flag));
    Destination.set(cpu_flags_zero_flag, Source.test(cpu_flags_zero_flag));
    Destination.set(cpu_flags_sign_flag, Source.test(cpu_flags_sign_flag));
    Destination.set(cpu_flags_direction_flag, Source.test(cpu_flags_direction_flag));
    Destination.set(cpu_flags_overflow_flag, Source.test(cpu_flags_overflow_flag));
    return Destination.to_ullong();
}

//
noinl bool NativeEmulatorVM(FIntelCoreData* CoreData, VM_GUEST_CONTEXT* GuestContext, const pv BufferRip)
{
    ZydisDecoder Decoder;
    ZydisDecoderInit(&Decoder, ZYDIS_MACHINE_MODE_LONG_64, ZYDIS_STACK_WIDTH_64);

    FEmulatorContext EmulatorContext(GuestContext, &Decoder, CoreData->CurrentEptEntry);
    if (!EmulatorContext.DecodeInstruction(BufferRip, static_cast<int>(CoreData->RipInstructionLength)))
    {
        if constexpr (debug_level < debug_mode::zydis_errors)
        {
            trace_fmt("decode instruction failed");
        }
        TERMINATE_PROCESS();
        return false;
    }

    if constexpr (debug_level < debug_mode::registers)
    {
        if (!EmulatorContext.disable_logger)
            DbgPrintRegisters(GuestContext);
    }

    if constexpr (debug_level < debug_mode::log_instruction || debug_level < debug_mode::trace)
    {
        if (!EmulatorContext.disable_logger)
            DbgPrintInstruction("Instruction", GuestContext->instruction, 16);
    }

    bool handled = false;
    switch (EmulatorContext.instr.mnemonic)
    {
    case ZYDIS_MNEMONIC_CALL:
    {
        trace_fmt("ZYDIS_MNEMONIC_CALL");
        TERMINATE_PROCESS();
        break;
    }
    case ZYDIS_MNEMONIC_JMP:
    {
        return zy_emu_jmp(&EmulatorContext);
    }
    case ZYDIS_MNEMONIC_NOP:
    {
        trace_fmt("ZYDIS_MNEMONIC_NOP");
        TERMINATE_PROCESS();
        break;
    }
    case ZYDIS_MNEMONIC_STOSB:
    case ZYDIS_MNEMONIC_STOSW:
    case ZYDIS_MNEMONIC_STOSD:
    case ZYDIS_MNEMONIC_STOSQ:
        return zy_emu_stos_(
            CoreData,
            &EmulatorContext,
            EmulatorContext.instr.mnemonic == ZYDIS_MNEMONIC_STOSQ
            ? 8
            : EmulatorContext.instr.mnemonic == ZYDIS_MNEMONIC_STOSD
            ? 4
            : EmulatorContext.instr.mnemonic == ZYDIS_MNEMONIC_STOSW
            ? 2
            : 1
        );
    case ZYDIS_MNEMONIC_MOVSB:
    case ZYDIS_MNEMONIC_MOVSW:
    case ZYDIS_MNEMONIC_MOVSD:
    case ZYDIS_MNEMONIC_MOVSQ:
        return zy_emu_movs_(
            CoreData,
            &EmulatorContext,
            EmulatorContext.instr.mnemonic == ZYDIS_MNEMONIC_MOVSQ
            ? 8
            : EmulatorContext.instr.mnemonic == ZYDIS_MNEMONIC_MOVSD
            ? 4
            : EmulatorContext.instr.mnemonic == ZYDIS_MNEMONIC_MOVSW
            ? 2
            : 1
        );
    case ZYDIS_MNEMONIC_PUSH:
    {
        //print_instruction("PUSH", emu_ctx.cpu_ctx->instruction, emu_ctx.instr.length);

        auto [Value, _] = EmulatorContext.ReadOperand(EmulatorContext.GetOperand(0));
        handled = true;
        GuestContext->rsp -= 0x8;
        write_guest_va_arr(GetGuestCr3(), GuestContext->rsp, &Value._u64, 8);
        break;
    }
    case ZYDIS_MNEMONIC_POP:
    {
        //print_instruction("POP", emu_ctx.cpu_ctx->instruction, emu_ctx.instr.length);
        zy_reg_val Value;
        zy_mem_op_wrapper(GuestContext->rsp, 0, &Value._u8, 8, false);
        EmulatorContext.WriteOperand(EmulatorContext.GetOperand(0), Value, 8);
        GuestContext->rsp += 0x8;
        handled = true;
        break;
    }

    default:
    {
        handled = NativeVM(CoreData, &EmulatorContext);
        break;
    }
    }

    if (handled)
    {
        EmulatorContext.SkipInstruction();
        return true;
    }

    if constexpr (debug_level < debug_mode::unhandled_registers_full)
    {
        DbgPrintRegisters(GuestContext);
    }

    if constexpr (debug_level < debug_mode::log_unhandled_instruction)
    {
        DbgPrintInstruction("Instruction", GuestContext->instruction, EmulatorContext.instr.length);
    }

    return false;
}

noinl bool LaunchVM(
    FIntelCoreData* CoreData,
    PVM_CONTEXT_XMM XmmContext,
    const EptHookEntryBase& EptEntry,
    const u64 RipVa,
    const VMX_EXIT_QUALIFICATION_EPT_VIOLATION& Qualification,
    const u64 VirtualAddress,
    u64 page_pfn_error,
    u64 page_va_error,
    bool IsHiddenPage)
{
    auto guest = VM_GUEST_CONTEXT(CoreData->GuestContext, XmmContext);
    auto InstructionRip = CoreData->Rip;
   
    if (!read_guest_va_arr(GetGuestCr3(), InstructionRip, &guest.instruction[0], static_cast<int>(CoreData->RipInstructionLength)))
    {
        trace_fmt("Invalid Rip");
    }

    const auto RspCurrent = _vmx_vmread(VMCS_GUEST_RSP);
    const auto EFlagsGuest = _vmx_vmread(VMCS_GUEST_RFLAGS);
    const auto EFlagsCurrent = IssolateEFlagsFromEmulator(_readrflags(), EFlagsGuest);

    guest.rsp = RspCurrent;
    guest.r_flags = EFlagsCurrent;
    guest.rip = InstructionRip;

    if (NativeEmulatorVM(CoreData, &guest, &guest.instruction[0]))
    {
        if constexpr (debug_level < debug_mode::registers)
        {
            DbgPrintRegisters(&guest);
        }

        if (EFlagsCurrent != guest.r_flags)
        {
            _vmx_vmwrite(VMCS_GUEST_RFLAGS, IssolateEFlagsFromEmulator(EFlagsGuest, guest.r_flags));
        }

        if (RspCurrent != guest.rsp)
        {
            _vmx_vmwrite(VMCS_GUEST_RSP, guest.rsp);
        }

        if (InstructionRip != guest.rip)
        {
            SetGuestRip(guest.rip);
        }

        return true;
    }

    if constexpr (debug_level < debug_mode::ept_detail_fatal)
    {
        new_ln();

        LOG("VM Guest:");
        LOG("              .CR0           %p", _vmx_vmread(VMCS_GUEST_CR0));
        LOG("              .CR3           %p", _vmx_vmread(VMCS_GUEST_CR3));
        LOG("              .CR4           %p", _vmx_vmread(VMCS_GUEST_CR4));
        LOG("              .Rsp           %p", _vmx_vmread(VMCS_GUEST_RSP));
        LOG("              .Rip           %p", _vmx_vmread(VMCS_GUEST_RIP));
        LOG("              .RFlags        %p", _vmx_vmread(VMCS_GUEST_RFLAGS));

        new_ln();
        LOG("VM Host:");
        LOG("              .CR0           %p", _vmx_vmread(VMCS_HOST_CR0));
        LOG("              .CR3           %p", _vmx_vmread(VMCS_HOST_CR3));
        LOG("              .CR4           %p", _vmx_vmread(VMCS_HOST_CR4));
        LOG("              .Rsp           %p", _vmx_vmread(VMCS_HOST_RSP));
        LOG("              .Rip           %p", _vmx_vmread(VMCS_HOST_RIP));

        new_ln();
        LOG("Qualification:");
        LOG("              .Read          %d", Qualification.ReadAccess);
        LOG("              .Write         %d", Qualification.WriteAccess);
        LOG("              .Execute       %d", Qualification.ExecuteAccess);
        LOG("              .EptReadable   %d", Qualification.EptReadable);
        LOG("              .EptWriteable  %d", Qualification.EptWriteable);
        LOG("              .EptExecutable %d", Qualification.EptExecutable);
        LOG("              .Flags         %p", Qualification.Flags);
        new_ln();
        LOG("VM Debug Data:");
        LOG("              .Self           %d", CoreData->SelfMode);
        
        LOG("              .RGVA Status    %d", read_guest_va_arr(GetGuestCr3(), InstructionRip, &guest.instruction[0], 15));

        LOG("              .Rip            %p { %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X }", RipVa,
            guest.instruction[0], guest.instruction[1], guest.instruction[2], guest.instruction[3],
            guest.instruction[4], guest.instruction[5], guest.instruction[6], guest.instruction[7],
            guest.instruction[8], guest.instruction[9], guest.instruction[10], guest.instruction[11],
            guest.instruction[12], guest.instruction[13], guest.instruction[14]);
        LOG("              .Entry          %p %d", EptEntry.GuestVirtualAddress, IsHiddenPage);
        LOG("              .READ_ADDRESS   %p", VirtualAddress);
        LOG("              .PfnPageErr     %p", page_pfn_error);
        LOG("              .VaError        %p", page_va_error);
        LOG("              .GuestVA        %p %d", EptEntry.GuestVirtualAddress, page_va_error == EptEntry.GuestVirtualAddress);
#if USE_DEBUG_PRINTS
        if(auto EntryEx = EptEntry.Cast<EptHookEntry>())
        {
            LOG("              .GuestPA        %p", EntryEx->GuestPhysicalAddress);
            LOG("              .GuestCr3       %p Current %p", EntryEx->GuestDirbase, GetGuestCr3());
        }
#endif
        QUERY_PTE QueryPte;
        LOG("              .NonCachedGPA   %p", gva2gpa(GetGuestCr3(), EptEntry.GuestVirtualAddress, &QueryPte));
        LOG("              .PML4E          %p nx: %d valid: %d pfn: %p w: %d", QueryPte.PML4E.value, QueryPte.PML4E.no_execute, QueryPte.PML4E.present, QueryPte.PML4E.pfn, QueryPte.PML4E.write);
        LOG("              .PDPTE          %p nx: %d valid: %d pfn: %p w: %d", QueryPte.PDPTE.value, QueryPte.PDPTE.no_execute, QueryPte.PDPTE.present, QueryPte.PDPTE.pfn, QueryPte.PDPTE.write);
        LOG("              .PDE            %p nx: %d valid: %d pfn: %p w: %d", QueryPte.PDE.value, QueryPte.PDE.no_execute, QueryPte.PDE.present, QueryPte.PDE.pfn, QueryPte.PDE.write);
        LOG("              .PTE            %p nx: %d valid: %d pfn: %p w: %d", QueryPte.PTE.value, QueryPte.PTE.no_execute, QueryPte.PTE.present, QueryPte.PTE.pfn, QueryPte.PTE.write);

        LOG("              .ExecutePfn     %p %d", EptEntry.ExecutePage.PageFrameNumber(), page_pfn_error == EptEntry.ExecutePage.PageFrameNumber());
        LOG("              .ReadWritePfn   %p %d", EptEntry.readwrite_pfn, page_pfn_error == EptEntry.readwrite_pfn);
        new_ln();
    }

    FastKill(12345678);

    return false;
}