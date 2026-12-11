#include "globals.hpp"

#include <utils/kernel/paging.hpp>

#define __INTRIN_H
#include <stl/fixed_queue.hpp>

#define EPT_SDK_WITHOUT_USERMODE
#include <ept/eptsdk.hpp>


#include <utils/kernel/port_debug.hpp>

noinl /*__forceinline*/ void HypervisorAuth()
{
    __asm
    {
        lea rdx, mapper_ctx
        mov rbx, [rdx + 8]map_ctx_t.BootGuid
        add rbx, 1
        mov[rdx + 8]map_ctx_t.BootGuid, rbx
        mov rax, 0xfacedead11223344
        mov rcx, EPT::HyperVCommand::SecurityPostCall
        mov rdx, [rdx]map_ctx_t.BootGuid
        cpuid
    }
}

noinl void FastKill(uint64_t ErrorCode, uint64_t Data, uint64_t Line)
{
    _asm {
        mov rbx, ErrorCode
        mov rsi, Data
        mov r15, Line
        ud2
        mov rax, 0
        mov qword ptr[rax], 1
        int 3
    }
}

//void* HookTest()
//{
//    com_printf("HOOK TEST");
//    return nullptr;
//}

void PostModThread()
{
    //com_printf("POST TEST");
    WaitFS();
    WaitServicesProcess();
    //RestoreBootPartState();

#ifdef DEBUG
    handle_hv_debug(L"\\??\\COM1");
    handle_hv_debug(L"\\??\\COM2");
    com_init();
    //com_printf("Booting");

    //Sleep(10000);

    //com_printf("Sleep End");

#endif
    //Sleep(2000);

    HyperVisorProtect(mapper_ctx.hv_allow_range);

    /*__asm
    {
        mov eax, 447A0000h
        movd xmm0, eax
        movd xmm1, eax
        movd xmm2, eax
        movd xmm3, eax
        movd xmm4, eax
        movd xmm5, eax
        movd xmm6, eax
        movd xmm7, eax
        movd xmm8, eax
        movd xmm9, eax
        movd xmm10, eax
        movd xmm11, eax
        movd xmm12, eax
        movd xmm13, eax
        movd xmm14, eax
        movd xmm15, eax

        mov rax, 0xfacedead11223344
        mov rcx, EPT::HyperVCommand::Test
        mov rdx, 0xFACEDEAD00000001
        mov rbx, 0xFACEDEAD00000002
        mov rbp, 0xFACEDEAD00000003
        mov rsi, 0xFACEDEAD00000004
        mov rdi, 0xFACEDEAD00000005
        mov r8, 0xFACEDEAD00000006
        mov r9, 0xFACEDEAD00000007
        mov r10, 0xFACEDEAD00000008
        mov r11, 0xFACEDEAD00000009
        mov r12, 0xFACEDEAD00000010
        mov r13, 0xFACEDEAD00000011
        mov r14, 0xFACEDEAD00000012
        mov r15, 0xFACEDEAD00000013
        
        cpuid
        cpuid
    }*/


    /*com_printf("START");
    auto [FuncBuffer, _] = KAlloc(0x2000, true);
    FuncBuffer += 0x1000 - 5;
    u8 OriginalPool[] = { 0x48, 0xB8, 0xCE, 0xFA, 0xCE, 0xFA, 0xCE, 0xFA, 0xCE, 0xFA, 0xC3, 0xCC, 0xCC };
    u8 EnqueuePatch[] = { 0x48, 0xB8, 0xAD, 0xDE, 0xCE, 0xFA, 0xAD, 0xDE, 0xCE, 0xFA, 0xFF, 0xE0, 0xCC };

    *reinterpret_cast<u64*>(&EnqueuePatch[2]) = reinterpret_cast<u64>(&HookTest);

    __memcpy(FuncBuffer, OriginalPool, sizeof OriginalPool);
    com_printf("ASSEMBLED AT: %p", FuncBuffer);
    com_printf("WITHOUT NPT: %p", reinterpret_cast<u64(*)()>(FuncBuffer)());
    for (size_t i = 0; i < sizeof EnqueuePatch; ++i)
    {
        EPT::EnqueueByte(reinterpret_cast<u64>(FuncBuffer + i)) = EnqueuePatch[i];
    }
    EPT::DequeueEntries();
    com_printf("WITH NPT(%d): %p", 0, reinterpret_cast<u64(*)()>(FuncBuffer)());
    for (size_t i = 0; i < 10; ++i)
    {
        com_printf("WITH NPT(%d): %p", i, reinterpret_cast<u64(*)()>(FuncBuffer)());
    }

    return;*/

    //if (mapper_ctx.PreprocessFaultCall)
    //{
    //    //com_printf("TEST");
    //    EPT::EnqueueRelativeVirtualAddress(
    //        reinterpret_cast<uint8_t*>(mapper_ctx.PreprocessFaultCall),
    //        mapper_ctx.PreprocessFaultFunc,
    //        1,
    //        mapper_ctx.PreprocessFaultOriginal);
    //}

    if (mapper_ctx.PreprocessFaultAddress)
    {
        for (int ByteIndex = 0; ByteIndex < mapper_ctx.PreprocessFaultBytesNum; ByteIndex++)
        {
            EPT::EnqueueByte(mapper_ctx.PreprocessFaultAddress + ByteIndex) =
                mapper_ctx.PreprocessFaultPatchBytes[ByteIndex];
        }
    }
    
    if (mapper_ctx.ProcessDeleteAddress)
    {
        for (int ByteIndex = 0; ByteIndex < mapper_ctx.ProcessDeleteBytesNum; ByteIndex++)
        {
            EPT::EnqueueByte(mapper_ctx.ProcessDeleteAddress + ByteIndex) =
                mapper_ctx.ProcessDeletePatchBytes[ByteIndex];
        }
    }

    if (mapper_ctx.TerminateProcessAddress)
    {
        for (int ByteIndex = 0; ByteIndex < mapper_ctx.TerminateProcessBytesNum; ByteIndex++)
        {
            EPT::EnqueueByte(mapper_ctx.TerminateProcessAddress + ByteIndex) =
                mapper_ctx.TerminateProcessPatchBytes[ByteIndex];
        }
    }

    //uint8_t&(*PostEnqueueByte)(const uint64_t, bool);

    reinterpret_cast<PDRIVER_INITIALIZE>(mapper_ctx.drv_ep_va)(static_cast<PDRIVER_OBJECT>(Kbase2), reinterpret_cast<PUNICODE_STRING>(0xface0000));
    
    HypervisorAuth();
    
    EPT::DequeueEntries();

    if (mapper_ctx.PostInit)
        mapper_ctx.PostInit();

    DiscardDrvData();

    ProkekDrvData();

    SelfMemCleanup(mapper_ctx.payload_self_clean_range.first, mapper_ctx.payload_self_clean_range.second);
}

#pragma code_seg(push)
#pragma code_seg("INIT")

__forceinline void InitializePTEBase()
{
    PHYSICAL_ADDRESS PhysAddr; ULONG64 Slot = 0;
    auto PFN = PTE{ _readcr3() & ~0xf }.pfn;
    PhysAddr.QuadPart = PFN << PAGE_SHIFT;
    auto PML4 = static_cast<PTE*>(ImpCall(MmGetVirtualForPhysical, PhysAddr));
    while (PML4[Slot].pfn != PFN) Slot++;
    PteBase = (Slot << 39) + 0xFFFF000000000000;
    PdeBase = PteBase + (Slot << 30);
    PpeBase = PdeBase + (Slot << 21);
    PxeBase = PpeBase + (Slot << 12);
}

auto DriverEntry()
{
    mapper_ctx.InitSkuSessionParameters();
    KeQueryPerformanceCounterFn = EPtr(reinterpret_cast<KeQueryPerformanceCounterDef>(mapper_ctx.QueryPerfCounterFn));
    const auto RetVal = ImpCall(KeQueryPerformanceCounter, nullptr).QuadPart;

    Kbase2 = get_ntos_base();

    ImpSet(ZwProtectVirtualMemory)
    ImpSet(PsGetProcessWow64Process)
    ImpSet(ZwQueryObject)
    ImpSet(ExAllocatePoolWithTag)
    ImpSet(ExFreePoolWithTag)
    ImpSet(IoGetCurrentProcess)
    ImpSet(KeAttachProcess)
    ImpSet(KeDelayExecutionThread)
    ImpSet(KeDetachProcess)
    ImpSet(MmIsAddressValid)
    ImpSet(ObfDereferenceObject)
    ImpSet(PsAcquireProcessExitSynchronization)
    ImpSet(PsGetProcessPeb)
    ImpSet(PsLookupProcessByProcessId)
    ImpSet(PsLookupThreadByThreadId)
    ImpSet(PsReleaseProcessExitSynchronization)
    ImpSet(ZwAllocateVirtualMemory)
    ImpSet(ZwClose)
    ImpSet(ZwFreeVirtualMemory)
    ImpSet(ZwQuerySystemInformation)
    ImpSet(ZwQueryVirtualMemory)
    ImpSet(MmGetVirtualForPhysical)
    ImpSet(PsCreateSystemThread)
    ImpSet(PsGetCurrentThreadId)
    ImpSet(ObReferenceObjectByName)
    ImpSet(ZwReadFile)
    ImpSet(ZwWriteFile)
    ImpSet(ZwCreateFile)
    ImpSet(ZwSetInformationFile)
    ImpSet(KeSetSystemAffinityThreadEx)
    ImpSet(IoAllocateMdl)
    ImpSet(IoFreeMdl)
    ImpSet(MmProbeAndLockPages)
    ImpSet(MmProbeAndLockSelectedPages)
    ImpSet(MmUnlockPages)
    ImpSet(memcpy)
    ImpSet(MmGetPhysicalAddress)
    ImpSet(MmRemovePhysicalMemory)
    ImpSet(KeInvalidateAllCaches);

    //call drvmain
    //if (mapper_ctx.drv_ep_va && !mapper_ctx.load_delay) {
    //	DRIVER_OBJECT fake_drvobj/*fix shit VMProtect*/;
    //	((PDRIVER_INITIALIZE)(mapper_ctx.drv_ep_va))(&fake_drvobj, (PUNICODE_STRING)0xface0000);
    //	DiscardDrvData();
    //	mapper_ctx.drv_ep_va = 0;
    //}


/*   auto& SecureBootTest = *reinterpret_cast<uint32_t*>(RVA(FindPattern(Kbase2, "8A 05 ? ? ? ? 24 01 88 02", E("PAGE")), 6));

   SecureBootTest = 0x101;*/

   /*EPT::FPageLock::MiLockPagedAddress = reinterpret_cast<decltype(EPT::FPageLock::MiLockPagedAddress)>(
       RVA(
           FindPattern(
               Kbase2,
               "E8 ? ? ? ? 85 C0 0F 84 ? ? ? ? 48 81 C3 00 10 00 00",
               E("PAGE")),
           5));*/


           //49 8B CC E8 ? ? ? ? 85 C0 0F 84 ? ? ? ? 4C 8B A4 24

       /*auto MmIsPfnPage = FindPattern(
           Kbase2,
           "48 B9 ? ? ? ? ? ? ? ? 48 8B 04 C1 48 C1 E8 ? 83 E0 01 C3",
           E(".text"));

       EPT::FPageLock::PfnDataBase = *reinterpret_cast<decltype(EPT::FPageLock::PfnDataBase)*>(MmIsPfnPage + 2);
       EPT::FPageLock::MiDoubleLockMdlPage = reinterpret_cast<decltype(EPT::FPageLock::MiDoubleLockMdlPage)>(RVA(FindPattern(
           Kbase2,
           "49 8B CC E8 ? ? ? ? 85 C0 0F 84 ? ? ? ? 4C 8B A4 24",
           E("PAGE")), 9));*/

           //EPT::FPageLock::PfnDataBaseBit = MmIsPfnPage[17];

           //EPT::DebugPointer((void*)EPT::FPageLock::PfnDataBase);
           //EPT::DebugPointer((void*)EPT::FPageLock::PfnDataBaseBit);

           /*InitializePTEBase();
           auto BaseAllowedRange = reinterpret_cast<pb>(mapper_ctx.hv_allow_range.first);
           for (const auto BaseAllowedRangeEnd = reinterpret_cast<pb>(mapper_ctx.hv_allow_range.second); BaseAllowedRange < BaseAllowedRangeEnd; BaseAllowedRange += PAGE_4KB)
           {
               const auto Pde = MiGetPdeAddress(BaseAllowedRange);
               Pde->no_execute = 0;
               Pde->write = 1;

               HyperVisorMakeExecutable(BaseAllowedRange);
           }*/

           //

#ifndef PROD

    /*auto IsPad = FindPattern(Kbase2, "F7 41 24 00 00 00 02 75 04 33 C0 C3");
    EPT::EnqueueByte(reinterpret_cast<u64>(IsPad)) = 0x31;
    EPT::EnqueueByte(reinterpret_cast<u64>(IsPad + 1)) = 0xC0;
    EPT::EnqueueByte(reinterpret_cast<u64>(IsPad + 2)) = 0xC3;*/



    /*auto Kek = FindPattern(Kbase2, "4C 8B 1D ? ? ? ? 48 85 C0");
    com_printf("Kek %p", Kek);
    EPT::EnqueueByte(reinterpret_cast<u64>(Kek)) = 0xFF;
    EPT::EnqueueByte(reinterpret_cast<u64>(Kek + 1)) = 0xE0;
    com_printf("DequeueEntries");
    EPT::DequeueEntries();
    com_printf("DequeueEntriesEnd");*/
#endif

    //PHYSICAL_ADDRESS PhysicalAddress;
    //PhysicalAddress.QuadPart = HyperVisorGetHVPageFrameNumber() << PAGE_SHIFT;

    //auto Test = static_cast<uint8_t*>(MmMapIoSpace(PhysicalAddress, 14, MmNonCached));

    //InitializePTEBase();
    ///*uint8_t Test[14]{};
    //ReadWritePaPageSimple(HyperVisorGetHVPageFrameNumber() << PAGE_SHIFT, &Test[0], sizeof(Test), false);*/

    ////Test[0] = 0xC3;
    //com_printf("%x %x %x %x %x %x %x",
    //    Test[0],
    //    Test[1],
    //    Test[2],
    //    Test[3],
    //    Test[4],
    //    Test[5],
    //    Test[6]);

    //com_printf("mapper_ctx.ThreadGadget", mapper_ctx.ThreadGadget);
    HANDLE thHandle;
    ImpCall(PsCreateSystemThread,
        &thHandle,
        THREAD_ALL_ACCESS,
        nullptr,
        nullptr,
        nullptr, //C3 CC CC CC
        mapper_ctx.ThreadGadget,//FF E1
        &PostModThread);
    ImpCall(ZwClose, thHandle);
    return RetVal;
}


//naked __attribute__((nodebug)) void DriverEntry()
//{
//    __asm
//    {
//        push rsi
//        push rdi
//        push rdx
//        push r8
//        push r9
//        push r10
//        push r11
//        push r12
//        push r13
//        push r14
//        xor ecx, ecx
//        call DriverEntry2
//        pop r14
//        pop r13
//        pop r12
//        pop r11
//        pop r10
//        pop r9
//        pop r8
//        pop rdx
//        pop rdi
//        pop rsi
//        mov  ebx, [mapper_ctx.EbxValue]
//        mov  rcx, [mapper_ctx.PostCallCode]
//        jmp  rcx
//    }
//}


#pragma code_seg(pop)
