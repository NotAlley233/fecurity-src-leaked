#include "globals.hpp"
#include "shared/state.hpp"

#include "platform/amd/svm.hpp"
#include "platform/amd/cpuid_handler.hpp"
#include "platform/amd/npf_handler.hpp"

//#include "debug/idt.hpp"
// HandleEptPointer @2 NONAME
// handle_bp @3 NONAME
// handle_pf @4 NONAME


bool MainHandler(void*, void*, VM_CONTEXT_AMD* GuestContext, VM_CONTEXT_XMM&)
{
    
    auto Vmcb = GetVmcb();
    const auto CoreState = GetCoreData();
    
    CoreState->Enter(GuestContext, Vmcb);

    bool VmExitHandled = false;

    switch (static_cast<Svm::SvmExitCode>(Vmcb->ControlArea.ExitCode))  // NOLINT(clang-diagnostic-switch-enum)
    {
    case Svm::SvmExitCode::VMEXIT_CPUID:
        {
            if (HyperVisorInitState)
            {
                VmExitHandled = HandleCpuId(CoreState, GuestContext, Vmcb);
            }
            else if (GuestContext->rcx == hv_security)
            {
                VmExitHandled = HyperVisorInitialize(CoreState, GuestContext, Vmcb);
            }
            break;
        }
    case Svm::SvmExitCode::VMEXIT_NPF:
        {
            VmExitHandled = HandleNptFault(CoreState, Vmcb);
            break;
        }
    default:
        break;
    }


    if (!VmExitHandled)
    {
        return false;
    }
    
    if (CoreState->SkipInstruction)
    {
        CoreState->SetRip(CoreState->NextInstructionRip());
    }

    return true;
}

naked __attribute__((nodebug)) void VmExitHandler(void*, void*)
{
    __asm
    {
        push rcx
        push rdx
        push r8
        push r9
        sub rsp, 0xE0

        mov r9, rsp
        movups[r9]VM_CONTEXT_XMM._6, xmm6
        movups[r9]VM_CONTEXT_XMM._7, xmm7
        movups[r9]VM_CONTEXT_XMM._8, xmm8
        movups[r9]VM_CONTEXT_XMM._9, xmm9
        movups[r9]VM_CONTEXT_XMM._10, xmm10
        movups[r9]VM_CONTEXT_XMM._11, xmm11
        movups[r9]VM_CONTEXT_XMM._12, xmm12
        movups[r9]VM_CONTEXT_XMM._13, xmm13
        movups[r9]VM_CONTEXT_XMM._14, xmm14
        movups[r9]VM_CONTEXT_XMM._15, xmm15


        sub rsp, 0x38
        call MainHandler
        add rsp, 0x38

        movups xmm6, [rsp]VM_CONTEXT_XMM._6
        movups xmm7, [rsp]VM_CONTEXT_XMM._7
        movups xmm8, [rsp]VM_CONTEXT_XMM._8
        movups xmm9, [rsp]VM_CONTEXT_XMM._9
        movups xmm10, [rsp]VM_CONTEXT_XMM._10
        movups xmm11, [rsp]VM_CONTEXT_XMM._11
        movups xmm12, [rsp]VM_CONTEXT_XMM._12
        movups xmm13, [rsp]VM_CONTEXT_XMM._13
        movups xmm14, [rsp]VM_CONTEXT_XMM._14
        movups xmm15, [rsp]VM_CONTEXT_XMM._15

        add rsp, 0xE0
        pop r9
        pop r8
        pop rdx
        pop rcx

        test al, al
        jz RedirectToOriginal
        mov rax, gs:0
        ret
        RedirectToOriginal:
        push[mapper_ctx_hv.OriginalHandler]
        ret
    }
}