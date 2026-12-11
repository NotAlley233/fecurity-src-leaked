#include "globals.hpp"

#include "shared/state.hpp"

#include "platform/intel/vmx.hpp"
#include "platform/intel/utils.hpp"

#include "platform/intel/ept/ept_entry.hpp"
#include "emulator/emulator.hpp"

#include "platform/intel/ept_mtf_handler.hpp"
#include "platform/intel/cpuid_hlt_handler.hpp"
#include "platform/intel/cpuid.hpp"

#include <crt/intrin.hpp>

#include <utils/shared/assembler.hpp>

//#include "test/ept.hpp"
//extern "C"
//{
//    naked void HandleEptPointer(EPT_POINTER* ept_ptr_ptr)
//    {
//        __asm
//        {
//            PUSHA
//            sub rsp, 0x28
//            call EptPointerProxy::OnUpdate
//            add rsp, 0x28
//            POPA
//            ret
//        }
//    }
//}


//bool MainHandler(void* Data, void* UnknownArgument, VM_CONTEXT_XMM& XmmContext)
//{
//    const auto GuestContext = *static_cast<PVM_CONTEXT*>(Data);
//
//    //set core state
//    auto CoreState = GetCoreData();
//    CoreState->GuestContext = GuestContext;
//    CoreState->SkipInstruction = false;
//    CoreState->Rip = GetGuestRip();
//    CoreState->RipInstructionLength = GetGuestInstructionLength();
//
//    const VMX_VMEXIT_REASON VmExitReason {
//        .Flags = static_cast<UINT32>(_vmx_vmread(VMCS_EXIT_REASON))
//    };
//
//    bool VmExitHandled = false;
//    switch (VmExitReason.BasicExitReason)
//    {
//    //case VMX_EXIT_REASON_EXECUTE_CPUID:
//    //    {
//    //        if(HyperVisorInitState)
//    //        {
//    //            VmExitHandled = HandleCpuId(CoreState, GuestContext/*, &XmmContext*/);
//    //        }
//    //        else if(GuestContext->rax == mapper_ctx_hv.exit_handler_key &&
//    //            GuestContext->rcx == hv_security)
//    //        {
//    //            VmExitHandled = HyperVisorInitialize(CoreState, GuestContext);
//    //        }
//    //        break;
//    //    }
//
//    /*case VMX_EXIT_REASON_EPT_VIOLATION:
//        {
//            if(HyperVisorInitState)
//            {
//                VmExitHandled = handle_ept(CoreState, &XmmContext);
//            }
//            break;
//        }*/
//
//    /*case VMX_EXIT_REASON_MONITOR_TRAP_FLAG:
//        {
//            VmExitHandled = CoreState->MonitorTrapFlag && HandleMonitorTrapFlag(GuestContext, CoreState);
//            break;
//        }*/
//
//    /*case VMX_EXIT_REASON_EXECUTE_HLT:
//        {
//            VmExitHandled = !HyperVisorInitState && HyperVisorInitialize(CoreState, GuestContext);
//            break;
//        }*/
//
//    default: break;
//    }
//    
//    if (!VmExitHandled)
//    {
//        //VM_CONTEXT_XMM::Save(&XmmContext);
//
//        return false;// mapper_ctx_hv.OriginalHandler.IntelHandler(Data, UnknownArgument);
//    }
//    
//    if (CoreState->SkipInstruction)
//    {
//        SetGuestRip(CoreState->Rip + CoreState->RipInstructionLength);
//    }
//
//    //VM_CONTEXT_XMM::Save(&XmmContext);
//    return true;
//}


constexpr auto VM_CONTEXTSZE = sizeof(VM_CONTEXT);

//naked __attribute__((nodebug)) void VmExitHandler(void*, void*)
//{
//    __asm
//    {
//        push rcx
//        push rdx
//        push r8
//        sub rsp, 0xE0
//
//        mov r8, rsp
//        movups[r8]VM_CONTEXT_XMM._6, xmm6
//        movups[r8]VM_CONTEXT_XMM._7, xmm7
//        movups[r8]VM_CONTEXT_XMM._8, xmm8
//        movups[r8]VM_CONTEXT_XMM._9, xmm9
//        movups[r8]VM_CONTEXT_XMM._10, xmm10
//        movups[r8]VM_CONTEXT_XMM._11, xmm11
//        movups[r8]VM_CONTEXT_XMM._12, xmm12
//        movups[r8]VM_CONTEXT_XMM._13, xmm13
//        movups[r8]VM_CONTEXT_XMM._14, xmm14
//        movups[r8]VM_CONTEXT_XMM._15, xmm15
//
//
//        sub rsp, 0x30
//        call MainHandler
//        add rsp, 0x30
//
//        movups xmm6, [rsp]VM_CONTEXT_XMM._6
//        movups xmm7, [rsp]VM_CONTEXT_XMM._7
//        movups xmm8, [rsp]VM_CONTEXT_XMM._8
//        movups xmm9, [rsp]VM_CONTEXT_XMM._9
//        movups xmm10, [rsp]VM_CONTEXT_XMM._10
//        movups xmm11, [rsp]VM_CONTEXT_XMM._11
//        movups xmm12, [rsp]VM_CONTEXT_XMM._12
//        movups xmm13, [rsp]VM_CONTEXT_XMM._13
//        movups xmm14, [rsp]VM_CONTEXT_XMM._14
//        movups xmm15, [rsp]VM_CONTEXT_XMM._15
//
//        add rsp, 0xE0
//        pop r8
//        pop rdx
//        pop rcx
//
//        test al, al
//        jz RedirectToOriginal
//        ret
//        RedirectToOriginal:
//        push [mapper_ctx_hv.OriginalHandler]
//        ret
//    }
//}

bool ExitHandlerInternal(void* Data, uint32_t ExitReason, VM_CONTEXT_XMM& XmmContext)
{
    const auto GuestContext = *static_cast<PVM_CONTEXT*>(Data);
    const auto CoreState = GetCoreData();
    CoreState->GuestContext = GuestContext;
    CoreState->SkipInstruction = false;
    CoreState->Rip = GetGuestRip();
    CoreState->RipInstructionLength = GetGuestInstructionLength();

    bool VmExitHandled = false;

    
    if(ExitReason == VMX_EXIT_REASON_EXECUTE_CPUID)
    {
        if (HyperVisorInitState)
            VmExitHandled = HandleCpuId(CoreState, GuestContext);
        else if (GuestContext->rax == mapper_ctx_hv.exit_handler_key && GuestContext->rcx == hv_security)
        {
            VmExitHandled = HyperVisorInitialize(CoreState, GuestContext);
        }
    }
    else if (ExitReason == VMX_EXIT_REASON_MONITOR_TRAP_FLAG)
    {
        VmExitHandled = CoreState->MonitorTrapFlag && HandleMonitorTrapFlag(GuestContext, CoreState);
    }

    if (!VmExitHandled)
    {
        return false;
    }

    if (CoreState->SkipInstruction)
    {
        SetGuestRip(CoreState->Rip + CoreState->RipInstructionLength);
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
        sub rsp, 0xE0

        mov r8, rsp
        movups[r8]VM_CONTEXT_XMM._6, xmm6
        movups[r8]VM_CONTEXT_XMM._7, xmm7
        movups[r8]VM_CONTEXT_XMM._8, xmm8
        movups[r8]VM_CONTEXT_XMM._9, xmm9
        movups[r8]VM_CONTEXT_XMM._10, xmm10
        movups[r8]VM_CONTEXT_XMM._11, xmm11
        movups[r8]VM_CONTEXT_XMM._12, xmm12
        movups[r8]VM_CONTEXT_XMM._13, xmm13
        movups[r8]VM_CONTEXT_XMM._14, xmm14
        movups[r8]VM_CONTEXT_XMM._15, xmm15


        sub rsp, 0x30
        call ExitHandlerInternal
        add rsp, 0x30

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
        pop r8
        pop rdx
        pop rcx

        test al, al
        jz RedirectToOriginal
        ret
        RedirectToOriginal:
        mov rax, [mapper_ctx_hv.OriginalHandler.IntelHandler]
        jmp rax
    }
}

bool OnEptViolationHandler(void* /*EptViolationData*/, void* Data, VM_CONTEXT_XMM& XmmContext)
{
    const auto GuestContext = *static_cast<PVM_CONTEXT*>(Data);
    const auto CoreState = GetCoreData();
    CoreState->GuestContext = GuestContext;
    CoreState->SkipInstruction = false;
    CoreState->Rip = GetGuestRip();
    CoreState->RipInstructionLength = GetGuestInstructionLength();

    if (HyperVisorInitState && 
        handle_ept(CoreState, &XmmContext) && 
        CoreState->SkipInstruction)
    {
        SetGuestRip(CoreState->Rip + CoreState->RipInstructionLength);
        return true;
    }

    return false;
}

naked __attribute__((nodebug)) void OnEptViolation(void*, void*)
{
    __asm
    {
        push rcx
        push rdx
        push r8
        sub rsp, 0xE0

        mov r8, rsp
        movups[r8]VM_CONTEXT_XMM._6, xmm6
        movups[r8]VM_CONTEXT_XMM._7, xmm7
        movups[r8]VM_CONTEXT_XMM._8, xmm8
        movups[r8]VM_CONTEXT_XMM._9, xmm9
        movups[r8]VM_CONTEXT_XMM._10, xmm10
        movups[r8]VM_CONTEXT_XMM._11, xmm11
        movups[r8]VM_CONTEXT_XMM._12, xmm12
        movups[r8]VM_CONTEXT_XMM._13, xmm13
        movups[r8]VM_CONTEXT_XMM._14, xmm14
        movups[r8]VM_CONTEXT_XMM._15, xmm15


        sub rsp, 0x30
        call OnEptViolationHandler
        add rsp, 0x30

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
        pop r8
        pop rdx
        pop rcx

        test al, al
        jz RedirectToOriginal
        ret
        RedirectToOriginal:
        push[mapper_ctx_hv.Handler2.IntelHandler]
        ret
    }
}