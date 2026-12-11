#include "../platform/amd/svm.hpp"

class VM_CONTEXT_AMD
{
    void* RaxPrivate_ = nullptr;
public:
    u64 rcx;
    u64 rdx;
    u64 rbx;
private:
    void* RspPrivate_ = nullptr;
public:
    u64 rbp;
    u64 rsi;
    u64 rdi;
    u64 r8;
    u64 r9;
    u64 r10;
    u64 r11;
    u64 r12;
    u64 r13;
    u64 r14;
    u64 r15;

    xmm_ xmm0;
    xmm_ xmm1;
    xmm_ xmm2;
    xmm_ xmm3;
    xmm_ xmm4;
    xmm_ xmm5;
};

class DECLSPEC_ALIGN(16) VM_CONTEXT_XMM
{
public:
    xmm_ _6;
    xmm_ _7;
    xmm_ _8;
    xmm_ _9;
    xmm_ _10;
    xmm_ _11;
    xmm_ _12;
    xmm_ _13;
    xmm_ _14;
    xmm_ _15;
};

using PVM_CONTEXT = VM_CONTEXT_AMD*;
using PVM_CONTEXT_XMM = VM_CONTEXT_XMM*;

class VM_GUEST_CONTEXT
{
    Svm::Vmcb* Vmcb_;
public:
    PVM_CONTEXT VmContext;
    PVM_CONTEXT_XMM XmmContext;
    u64 rax = 0;
    u64 rip = 0;
    u64 rsp = 0;
    u64 r_flags = 0;
    u8 instruction[16]{};

    static inline u64 IssolateEFlagsFromEmulator(std::bitset<64> Destination, const std::bitset<64> Source)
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

    explicit VM_GUEST_CONTEXT(Svm::Vmcb* Vmcb, VM_CONTEXT_AMD* Context, const PVM_CONTEXT_XMM XmmContext_) :
        Vmcb_(Vmcb),
        VmContext(Context),
        XmmContext(XmmContext_)
    {
        rax = Vmcb->StateSaveArea.Rax;
        rip = Vmcb->StateSaveArea.Rip;
        rsp = Vmcb->StateSaveArea.Rsp;
        r_flags = IssolateEFlagsFromEmulator(_readrflags(), Vmcb->StateSaveArea.Rflags);
    }

    void ApplyContext() const
    {
        Vmcb_->StateSaveArea.Rax = rax;
        Vmcb_->StateSaveArea.Rip = rip;
        Vmcb_->StateSaveArea.Rsp = rsp;
        Vmcb_->StateSaveArea.Rflags = IssolateEFlagsFromEmulator(Vmcb_->StateSaveArea.Rflags, r_flags);
    }

    [[nodiscard]] bool test(const int flag) const
    {
        return std::bitset<64>(r_flags).test(flag);
    }

    void set(const int flag, const bool _Val = true)
    {
        r_flags = std::bitset<64>(r_flags).set(flag, _Val).to_ullong();
    }
};

enum class EPurposePage
{
    Temp1,
    Temp2,
    NumberOfPages,
};

constexpr_addr(pb, MappedHostPhys, (mapped_host_phys_pml << PXI_SHIFT));
constexpr_addr(u64, MappedHostPhysAsU64, (mapped_host_phys_pml << PXI_SHIFT));
constexpr_addr(pb, MappedHostPhysEnd, MappedHostPhys + (mapped_host_phys_gb * PAGE_1GB))

class FAmdCoreData
{
    Svm::Vmcb* Vmcb_ = nullptr;
    PVM_CONTEXT GuestContext_ = nullptr;
public:
    u64 Rip = 0;
    u64 Cr3 = 0;
    constexpr FAmdCoreData() = default;

    [[nodiscard]] Svm::Vmcb* Vmcb() const
    {
        return Vmcb_;
    }

    void Enter(const PVM_CONTEXT GuestContext, Svm::Vmcb* Vmcb)
    {
        GuestContext_ = GuestContext;
        Vmcb_ = Vmcb;
        Rip = Vmcb->Rip();
        Cr3 = Vmcb->Cr3();
        SkipInstruction = false;
    }

    void SetRip(const u64 NewRip) const
    {
        Vmcb_->StateSaveArea.Rip = NewRip;
    }

    [[nodiscard]] auto& Rsp() const
    {
        return Vmcb_->StateSaveArea.Rsp;
    }

    [[nodiscard]] auto& NextInstructionRip() const
    {
        return Vmcb_->ControlArea.NextRip;
    }

    [[nodiscard]] auto InstructionLength() const
    {
        return Vmcb_->InstructionLength();
    }
    
    class EptHookEntry* CurrentEptEntry = nullptr;

    bool SkipInstruction = false;
    bool SelfMode = false;
    bool WriteMode = false;
    bool ScopeMode = false;

    u64 InterruptibilityState{};
};

constexpr int NumCoresMax = 32;

#pragma clang section bss=".pad"

inline FAmdCoreData CoresData[NumCoresMax] = {};

#pragma clang section bss=""


inline FAmdCoreData* GetCoreData()
{
    return &CoresData[GetCurrentCoreId()];
}