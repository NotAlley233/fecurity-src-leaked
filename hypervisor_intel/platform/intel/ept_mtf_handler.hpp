#pragma once

#include <optional>
#include <ranges>

#include "memory/paging.hpp"

noinl FSplitResource Split1GbEpt(
    const ULONG64 ppd_pte,
    const EPT_PDPTE& PDPTE, 
    const FReservedPage& ReservedPage = AllocPageWithoutReset())
{
    const u64 PageFrameNumber = static_cast<u64>(PDPTE.page1gb.PagePhysicalPfn) << 9;

    for (size_t i = 0; i < 512; ++i)
    {
        auto& EptPde = reinterpret_cast<EPT_PDE*>(ReservedPage.VirtualAddress)[i];
        EptPde.val = 0;
        EptPde.page2mb.ReadAccess = true;
        EptPde.page2mb.WriteAccess = true;
        EptPde.page2mb.ExecuteAccess = true;
        EptPde.page2mb.LargePage = true;
        EptPde.page2mb.UserModeExecuteAccess = true;
        EptPde.page2mb.Type = PDPTE.page1gb.Type;
        EptPde.page2mb.IgnorePat = PDPTE.page1gb.IgnorePat;
        EptPde.page2mb.SuppressVe = PDPTE.page1gb.SuppressVe;
        EptPde.page2mb.PagePhysicalPfn = PageFrameNumber + i;
    }

    EPT_PDPTE Build = {
        .val = 0
    };

    //Build.page1gb.LargePage = false; //Val = 0
    Build.page2mb.ReadAccess = true;
    Build.page2mb.WriteAccess = true;
    Build.page2mb.ExecuteAccess = true;
    Build.page2mb.UserModeExecuteAccess = true;
    Build.page2mb.EptPdePhysicalPfn = ReservedPage.PageFrameNumber();

    return {
    	UpdateEptEntry(ppd_pte, Build.val, true, true),
    	ReservedPage,
        ppd_pte
    };
}

noinl FSplitResource Split2MbEpt(
    const ULONG64 pe_pde,
    const EPT_PDE& ept_pde,
    const FReservedPage& ReservedPage = AllocPageWithoutReset())
{
    const u64 PageFrameNumber = static_cast<u64>(ept_pde.page2mb.PagePhysicalPfn) << 9ui64;

    for (size_t i = 0; i < 512; ++i)
    {
        auto& EptPte = reinterpret_cast<EPT_PTE*>(ReservedPage.VirtualAddress)[i];
        EptPte.Flags = 0;
        EptPte.ReadAccess = true;
        EptPte.WriteAccess = true;
        EptPte.ExecuteAccess = true;
        EptPte.UserModeExecuteAccess = true;
        EptPte.Type = ept_pde.page2mb.Type;
        EptPte.IgnorePat = ept_pde.page2mb.IgnorePat;
        EptPte.SuppressVe = ept_pde.page2mb.SuppressVe;
        EptPte.PageFrameNumber = PageFrameNumber + i;
    }

    EPT_PDE Build{
        .val = 0
    };
    Build.page4kb.ReadAccess = true;
    Build.page4kb.WriteAccess = true;
    Build.page4kb.ExecuteAccess = true;
    Build.page4kb.UserModeExecuteAccess = true;
    Build.page4kb.EptPtePhysicalPfn = ReservedPage.PageFrameNumber();

    return { UpdateEptEntry(pe_pde, Build.val, true, true), ReservedPage, pe_pde };
}

struct SplitData
{
    QUERY_EPT Query{};
    FSplitResources Splits;
    u64 GuestPhysical = 0;
};

noinl u64 IsPage4Kb(const u64& VirtualAddress, const u64 GuestDirBase = GetGuestCr3())
{
    const auto GuestPhysical = gva2gpa(GuestDirBase, VirtualAddress);
    if (!GuestPhysical)
        return 0;

    QUERY_EPT Query;
    if (!gpa2hpa(GuestPhysical, &Query))
        return 0;

    if (Query.page_size != PAGE_4KB)
        return 0;

    return Query.EPTE.PageFrameNumber;
}

noinl std::optional<SplitData> SplitGuestPhysical(const u64& GuestPhysical)
{
    SplitData Result{};
    Result.GuestPhysical = GuestPhysical;
    while (gpa2hpa(Result.GuestPhysical, &Result.Query))
    {
        if (Result.Query.page_size == PAGE_1GB)
        {
            //LOG("1GB -> 2MB");
            Result.Splits._1Gb = Split1GbEpt(Result.Query.PEPDPTE, Result.Query.EPDPTE);
            continue;
        }

        if (Result.Query.page_size == PAGE_2MB)
        {
            //LOG("2MB -> 4KB");
            Result.Splits._2Mb = Split2MbEpt(Result.Query.PEPDE, Result.Query.EPDE);
            continue;
        }

        if (Result.Query.page_size == PAGE_4KB)
            return Result;

        break;
    }

    return std::nullopt;
}

inl void DeSplitGuestPhysical(FSplitResources& SplitResources)
{
    if (auto& Reference = SplitResources._2Mb.Reference)
    {
        //LOG("4KB -> 2MB");
        UpdateEptEntry(Reference, SplitResources._2Mb.OriginalFlags, true, true);
        Reference = 0;
    }

    if (auto& Reference = SplitResources._1Gb.Reference)
    {
        //LOG("2MB -> 1GB");
        UpdateEptEntry(Reference, SplitResources._1Gb.OriginalFlags, true, true);
        Reference = 0;
    }
}

inl std::optional<SplitData> SplitGuestVirtual(const u64& VirtualAddress, const u64 GuestDirBase = GetGuestCr3())
{
    const auto GuestPhysical = gva2gpa(GuestDirBase, VirtualAddress);
    if (!GuestPhysical)
        return std::nullopt;

    return SplitGuestPhysical(GuestPhysical);
}


inline Atomic::Spinlock EptLock = {};

noinl EptManagerResponseStatus AddNewPatches(EptHookEntry* Entry, EptEntryManager& InParams)
{
    for (auto& NewPatch : InParams.Buffer)
    {
        if (const auto InfoForUpdate = Entry->GetPatchByteInfo(NewPatch.Offset))
        {
            InfoForUpdate->Byte = NewPatch.Byte;
            continue;
        }

        if (Entry->PatchedBytes.size() == 128)
            return EptManagerResponseStatus::PatchedByteBufferOverflow;

        Entry->PatchedBytes.push_back(NewPatch);
    }

    return EptManagerResponseStatus::Success;
}

noinl EptManagerResponseStatus AddNewPatches(EptHookEntry* Entry, const EptEntryStreaming& InParams)
{
    for (uint8_t ByteIndex = 0; ByteIndex < InParams.BufferSize; ByteIndex++)
    {
        Entry->Streaming.Buffer[Entry->Streaming.Size++] = InParams.PushGuestBuffer[ByteIndex];
    }

    return EptManagerResponseStatus::Success;
}

noinl EptManagerResponseStatus ApplyNewPatchesEpt(const EptHookEntryBase* Entry, bool UpdateGlobal = true)
{
    EPT_PTE ept_pte {
        .Flags = Entry->pte_val
    };

    const auto EptEntry = Entry->Cast<EptHookEntry>();
    if(EptEntry)
    {
        switch (EptEntry->Type)
        {
        case EptEntryHookType::FixedBytes:
        {
            const HyperVMemoryPage TempPage{};
            read_pa_arr(Entry->readwrite_pfn << PAGE_SHIFT, TempPage.Buffer(), PAGE_4KB);
            for (auto [Offset, Byte] : EptEntry->PatchedBytes)
                TempPage.Buffer()[Offset] = Byte;
            Entry->ExecutePage.CopyFrom(TempPage);
            break;
        }
        case EptEntryHookType::Streaming:
        {
            const HyperVMemoryPage TempPage{};
            read_pa_arr(Entry->readwrite_pfn << PAGE_SHIFT, TempPage.Buffer(), PAGE_4KB);
            for (uint16_t ByteIndex = 0; ByteIndex < EptEntry->Streaming.Size; ByteIndex++)
                TempPage.Buffer()[ByteIndex] = EptEntry->Streaming.Buffer[ByteIndex];
            Entry->ExecutePage.CopyFrom(TempPage);
            break;
        }
        case EptEntryHookType::Unknown:
            return EptManagerResponseStatus::UnhandledError;
        }
    }
    else
    {
        ept_pte.ReadAccess = false;
        ept_pte.WriteAccess = false;
        ept_pte.ExecuteAccess = true;
        ept_pte.UserModeExecuteAccess = true;
        ept_pte.PageFrameNumber = Entry->ExecutePage.PageFrameNumber();
        UpdateEptEntry(Entry->ppte, ept_pte.Flags, true, UpdateGlobal);
        return EptManagerResponseStatus::Success;
    }

    ept_pte.ReadAccess = false;
    ept_pte.WriteAccess = false;
    ept_pte.ExecuteAccess = true;
    ept_pte.UserModeExecuteAccess = true;
    ept_pte.PageFrameNumber = Entry->ExecutePage.PageFrameNumber();
    EptEntry->last_pte_value = ept_pte.Flags;
    UpdateEptEntry(Entry->ppte, ept_pte.Flags, true, UpdateGlobal);

    return EptManagerResponseStatus::Success;
}


noinl EptManagerResponseStatus UnloadEntry(EptHookEntry* Entry)
{
    EPT_PTE BuildPte
    {
      .Flags = Entry->pte_val
    };
    BuildPte.PageFrameNumber = Entry->orig_pfn;
    UpdateEptEntry(Entry->ppte, BuildPte.Flags, true, true);

    Entry->ReleaseSplits(true);
    Entry->Release(true);

    //LOG("Unload %p", Entry->GuestVirtualAddress);

    return EptManagerResponseStatus::Success;
}

inline void EptHookEntry::ReleaseSplits(bool AddSplitToReleaseQueue)
{
    DeSplitGuestPhysical(SplitResources);

    if(AddSplitToReleaseQueue)
    {
        if (SplitResources._2Mb.ReservedPage)
        {
            UnloadReservedPagesQueue.push(SplitResources._2Mb.ReservedPage.PageNumber);
            SplitResources._2Mb.ReservedPage = {};
        }

        if (SplitResources._1Gb.ReservedPage)
        {
            UnloadReservedPagesQueue.push(SplitResources._1Gb.ReservedPage.PageNumber);
            SplitResources._1Gb.ReservedPage = {};
        }
    }
}

inline void EptHookEntry::Release(bool AddSplitToReleaseQueue)
{
    if (AddSplitToReleaseQueue)
    {
        /*if (Type == EptEntryHookType::Streaming && Streaming.PageFrameNumber)
        {
            UnloadReservedPagesQueue.push_back(Streaming.PageNumber);

            ReleasePage(Streaming.PageFrameNumber);
            Streaming.PageFrameNumber = 0;
        }*/
        if(!ExecutePage.IsStatic())
			UnloadReservedPagesQueue.push(ExecutePage.PageNumber);
    }
    else
    {
        ExecutePage.Release();
    }
    ExecutePage = {};
}


noinl EptManagerResponseStatus HeartbeatEPT(EptHookEntry* Entry)
{
    if(QueueGigabytePages.size() == 64)
    {
	    for (int i = 0; i < 36; ++i)
	    {
            auto PageNumber = QueueGigabytePages.dequeue();
            trace_fmt("QueueGigabytePages %d", QueueGigabytePages);
            ReleasePageByPageNumber(PageNumber.PageNumber);
	    }
    }

    if (QueueMbPages.size() == 64)
    {
        for (int i = 0; i < 36; ++i)
        {
            auto PageNumber = QueueMbPages.dequeue();
            trace_fmt("QueueMbPages %d", PageNumber);
            ReleasePageByPageNumber(PageNumber.PageNumber);
        }
    }

    const auto GuestPhysical = gva2gpa(Entry->GuestDirbase, Entry->GuestVirtualAddress);

    if (GuestPhysical != Entry->GuestPhysicalAddress)
        return EptManagerResponseStatus::UnloadedPage;

    QUERY_EPT Query;
    const auto HostPhysical = gpa2hpa(GuestPhysical, &Query);
    if (!HostPhysical)
        return EptManagerResponseStatus::UnloadedPage;

    if (Query.page_size == PAGE_4KB &&
        !QueueMbPages.exists(Query.EPDPTE.page2mb.EptPdePhysicalPfn) &&
        Query.PEPTE == Entry->ppte)
    {
        if(Query.EPTE.Flags == Entry->last_pte_value)
            return EptManagerResponseStatus::Success;

        /*if (!Query.EPTE.ReadAccess &&
            !Query.EPTE.WriteAccess &&
            Query.EPTE.ExecuteAccess &&
            Query.EPTE.UserModeExecuteAccess)
        {
            if (Query.EPTE.PageFrameNumber == Entry->ExecutePage.PageFrameNumber())
                return EptManagerResponseStatus::Success;
        }
        else if (Query.EPTE.ReadAccess &&
            !Query.EPTE.ExecuteAccess &&
            !Query.EPTE.UserModeExecuteAccess)
        {
            if (Query.EPTE.PageFrameNumber == Entry->readwrite_pfn)
                return EptManagerResponseStatus::Success;
        }*/
    }

    EPT_PTE RestorePTE {
        .Flags = Entry->pte_val
    };
    RestorePTE.PageFrameNumber = Entry->orig_pfn;

    UpdateEptEntry(Entry->ppte, RestorePTE.Flags, true, true);

    auto& Resources = Entry->SplitResources;

    do
    {
        if (Query.page_size == PAGE_1GB)
        {
            if (const auto Reference = Resources._1Gb.Reference)
            {
                UpdateEptEntry(Reference, Resources._1Gb.OriginalFlags, true, true);

                //LOG("Releasing GB Split");

                if (!QueueGigabytePages.exists(Resources._1Gb.ReservedPage))
                    QueueGigabytePages.push(Resources._1Gb.ReservedPage);

                Resources._1Gb.ReservedPage = {};
                Resources._1Gb.Reference = 0;
            }

            if (const auto Reference = Resources._2Mb.Reference)
            {
                UpdateEptEntry(Reference, Resources._2Mb.OriginalFlags, true, true);

                //LOG("Releasing Mb Split");

                if (!QueueMbPages.exists(Resources._2Mb.ReservedPage))
					QueueMbPages.push(Resources._2Mb.ReservedPage);

                Resources._2Mb.ReservedPage = {};
                Resources._2Mb.Reference = 0;
            }

            Entry->SplitResources._1Gb = Split1GbEpt(Query.PEPDPTE, Query.EPDPTE);
            continue;
        }

        if (Query.page_size == PAGE_2MB)
        {
            if (auto& Reference = Resources._2Mb.Reference)
            {
                UpdateEptEntry(Reference, Resources._2Mb.OriginalFlags, true, true);
                Reference = 0;

                if(!QueueMbPages.exists(Resources._2Mb.ReservedPage))
					QueueMbPages.push(Resources._2Mb.ReservedPage);

                Resources._2Mb.ReservedPage = {};
            }

            Entry->SplitResources._2Mb = Split2MbEpt(Query.PEPDE, Query.EPDE);
            continue;
        }

        break;
    } while (gpa2hpa(GuestPhysical, &Query));

    if (Query.page_size != PAGE_4KB)
        return EptManagerResponseStatus::AddressTranslatorError;

    Entry->ppte = Query.PEPTE;
    Entry->pte_val = Query.EPTE.Flags;

    if(Query.EPTE.PageFrameNumber != Entry->ExecutePage.PageFrameNumber())
    {
        if (Entry->readwrite_pfn == Entry->orig_pfn)
            Entry->readwrite_pfn = Entry->orig_pfn = Query.EPTE.PageFrameNumber;
        else
            Entry->orig_pfn = Query.EPTE.PageFrameNumber;
    }

    if (const auto Status = ApplyNewPatchesEpt(Entry); Status != EptManagerResponseStatus::Success)
        return Status;

    return EptManagerResponseStatus::PageReloaded;
}

inl EptManagerResponseStatus HeartbeatAll(EptManagerResponseStatus ReturnStatus = EptManagerResponseStatus::Success)
{
    for (auto& Entry : g_EptQueue)
    {
	    if (const auto Status = HeartbeatEPT(&Entry); Status == EptManagerResponseStatus::PageReloaded)
            return HeartbeatAll(Status);

        /*if (Status == EptManagerResponseStatus::Success)
            continue;*/

        ///trace_fmt("Sync Error %p with code %p", Entry.GuestVirtualAddress, Status);

        //return Status;
    }
    return ReturnStatus;
}

noinl EptManagerResponseStatus InstallEptHide(u64 VirtualAddress)
{
    Threading::AutoLock LockEpt(&EptLock);

    if (!VirtualAddress)
    {
        trace_fmt("VirtualAddress is null");
        return EptManagerResponseStatus::InvalidVirtualAddress;
    }

    if (EptHookEntry::Lookup(VirtualAddress) != nullptr)
        return EptManagerResponseStatus::AlreadyExists;

    //if(!g_EptQueueHidePages.empty())
    //    return EptManagerResponseStatus::AlreadyExists;

    auto QueryResultOpt = SplitGuestVirtual(VirtualAddress);
    if (!QueryResultOpt)
        return EptManagerResponseStatus::AddressTranslatorError;

    auto& [QueryResult, SplitResources, GuestAddress] = QueryResultOpt.value();

    const auto OriginalPageFrameNumber = QueryResult.EPTE.PageFrameNumber;

    //LOG("%d", g_EptQueueHidePages.size());

    auto& Entry = g_EptQueueHidePages.allocate();
    Entry = EptHookEntryBase{
        .GuestVirtualAddress = VirtualAddress,
        .ppte = QueryResult.PEPTE,
        .pte_val = QueryResult.EPTE.Flags,
        .readwrite_pfn = GetDummyPageFrameNumber(g_EptQueueHidePages.size() % DummyPagesCount),
        .ExecutePage = FReservedPage(nullptr, OriginalPageFrameNumber),
    };

    return ApplyNewPatchesEpt(&Entry);
}

noinl EptManagerResponseStatus InstallEpt(const PVM_CONTEXT VmContext, u64 InParamsVirtualAddress)
{
    Threading::AutoLock LockEpt(&EptLock);

    const auto GuestCr3 = GetGuestCr3();

    EptEntryManager InParams;
    read_guest_va_arr(GuestCr3, InParamsVirtualAddress, &InParams, sizeof(EptEntryManager));

    VmContext->rcx = GetEptPointer().Flags;

    if(!InParams.VirtualAddress)
    {
        trace_fmt("VirtualAddress is null");
        return EptManagerResponseStatus::InvalidVirtualAddress;
    }

    auto Entry = EptHookEntry::Lookup<EptHookEntry>(InParams.VirtualAddress);
    if (Entry)
    {
        if (Entry->Type != EptEntryHookType::FixedBytes)
        {
            return EptManagerResponseStatus::EntryTypeMismatch;
        }

        AddNewPatches(Entry, InParams);

        if (const auto Status = HeartbeatEPT(Entry); 
            Status != EptManagerResponseStatus::PageReloaded &&
            Status != EptManagerResponseStatus::Success)
            return Status;

        return ApplyNewPatchesEpt(Entry);
    }

    auto QueryResultOpt = SplitGuestVirtual(InParams.VirtualAddress, GuestCr3);
    if (!QueryResultOpt)
        return EptManagerResponseStatus::AddressTranslatorError;

    auto [QueryResult, SplitResources, GuestAddress] = QueryResultOpt.value();

    if (!Entry)
        Entry = &g_EptQueue.allocate();

    *Entry = EptHookEntry
    {
        EptHookEntryBase{
            .GuestVirtualAddress = InParams.VirtualAddress,
            .ppte = QueryResult.PEPTE,
            .pte_val = QueryResult.EPTE.Flags,
            .readwrite_pfn = QueryResult.EPTE.PageFrameNumber,
            .ExecutePage = AllocPageWithoutReset(),
        },
        .GuestPhysicalAddress = GuestAddress,
        .GuestDirbase = GuestCr3,
        .orig_pfn = QueryResult.EPTE.PageFrameNumber,
        .SplitResources = SplitResources,
        .PatchedBytes = InParams.Buffer,
        .MarkForDelete = InParams.MarkForDeleteForRequest,
        .Type = EptEntryHookType::FixedBytes
    };
    
    AddNewPatches(Entry, InParams);

    return ApplyNewPatchesEpt(Entry);
}

inl EptManagerResponseStatus InstallEptStreaming(u64)
{
    //TODO Rework EptStreaming
    return EptManagerResponseStatus::MethodNotImplemented;
}

noinl bool HandleEntryEptViolation(
    FIntelCoreData* CoreState,
    EptHookEntryBase& EptEntry,
    const PVM_CONTEXT_XMM XmmContext,
    u64 VirtualAddress,
    u64 PageFrameNumberError,
    u64 rip_va,
    u64 rip_va_align_4k,
    u64 page_va_error,
    const VMX_EXIT_QUALIFICATION_EPT_VIOLATION& Qualification,
    bool IsPageHidden)
{
    const bool read_failure = Qualification.ReadAccess && !Qualification.EptReadable;
    const bool write_failure = Qualification.WriteAccess && !Qualification.EptWriteable;
    const bool exec_failure = Qualification.ExecuteAccess && !Qualification.EptExecutable;

    /*if(!IsPageHidden)
        EptLock.Wait();*/

    CoreState->CurrentEptEntry = &EptEntry;

    const bool SelfDrvAccess = IsInAllowedAccessRange<false>(rip_va_align_4k) && IsInAllowedAccessRange<false>(page_va_error);

    /*if(IsPageHidden)
    {
        HiddenPagesCounter++;
        if (SelfDrvAccess)
            HiddenPagesCounterSelf++;
    }*/

    CoreState->SelfMode = SelfDrvAccess;

    if ((EptEntry.GuestVirtualAddress == rip_va_align_4k || SelfDrvAccess) && (read_failure || write_failure))
    {
        return LaunchVM(
            CoreState,
            XmmContext,
            EptEntry,
            rip_va,
            Qualification,
            VirtualAddress,
            PageFrameNumberError,
            page_va_error,
            IsPageHidden);
    }

    EPT_PTE EptPte{
        .Flags = EptEntry.pte_val
    };

    if (exec_failure)
    {
        EptPte.ReadAccess = false;
        EptPte.WriteAccess = false;
        EptPte.ExecuteAccess = true;
        EptPte.UserModeExecuteAccess = true;
        EptPte.PageFrameNumber = EptEntry.ExecutePage.PageFrameNumber();
    }
    else if (write_failure)
    {
        EptPte.ReadAccess = true;
        EptPte.WriteAccess = true;
        EptPte.ExecuteAccess = false;
        EptPte.UserModeExecuteAccess = false;
        EptPte.PageFrameNumber = EptEntry.readwrite_pfn;
        CoreState->WriteMode = true;
        SetMtfHandler(true, CoreState);
    }
    else if (read_failure)
    {
        EptPte.ReadAccess = true;
        EptPte.WriteAccess = false;
        EptPte.ExecuteAccess = false;
        EptPte.UserModeExecuteAccess = false;
        EptPte.PageFrameNumber = SelfDrvAccess ? EptEntry.ExecutePage.PageFrameNumber() : EptEntry.readwrite_pfn;
        if(IsPageHidden)
        {
            SetMtfHandler(true, CoreState);
        }
    }
    else
    {
        return false;
    }
    
    if(!IsPageHidden)
    {
        reinterpret_cast<EptHookEntry*>(&EptEntry)->last_pte_value = EptPte.Flags;
    }

    UpdateEptEntry(EptEntry.ppte, EptPte.Flags, true);

    return true;
}

bool handle_ept(FIntelCoreData* CoreState, const PVM_CONTEXT_XMM XmmContext,
    const VMX_EXIT_QUALIFICATION_EPT_VIOLATION& Qualification = { .Flags = _vmx_vmread(VMCS_EXIT_QUALIFICATION) })
{
    const auto VirtualAddress = _vmx_vmread(VMCS_EXIT_GUEST_LINEAR_ADDRESS);
    const auto PhysicalAddress = _vmx_vmread(VMCS_GUEST_PHYSICAL_ADDRESS);
    const auto page_va_error = VirtualAddress & 0xFFFFFFFFFFFFF000;
    const auto page_pfn_error = PhysicalAddress >> 12;

    const auto rip_va = CoreState->Rip;
    const auto rip_va_align_4k = rip_va & 0xFFFFFFFFFFFFF000;

    for (auto& EptEntry : g_EptQueue)
    {
        if (page_pfn_error == EptEntry.ExecutePage.PageFrameNumber() ||
            page_pfn_error == EptEntry.readwrite_pfn)
        {
            return
                HandleEntryEptViolation(
                    CoreState, 
                    EptEntry,
                    XmmContext, 
                    VirtualAddress, 
                    page_pfn_error, 
                    rip_va,
                    rip_va_align_4k,
                    page_va_error, 
                    Qualification,
                    false);
        }
    }

    for (auto& EptEntry : g_EptQueueHidePages)
    {
        if (page_pfn_error == EptEntry.ExecutePage.PageFrameNumber() ||
            (page_va_error == EptEntry.GuestVirtualAddress))
        {
            return
                HandleEntryEptViolation(
                    CoreState,
                    EptEntry,
                    XmmContext,
                    VirtualAddress,
                    page_pfn_error,
                    rip_va,
                    rip_va_align_4k,
                    page_va_error,
                    Qualification,
                    true);
        }
    }

    if constexpr (debug_level < debug_mode::ept_detail)
    {
        const bool read_failure = Qualification.ReadAccess && !Qualification.EptReadable;
        const bool write_failure = Qualification.WriteAccess && !Qualification.EptWriteable;
        const bool exec_failure = Qualification.ExecuteAccess && !Qualification.EptExecutable;

        trace_fmt("%p %p, r:%d,w:%d,x:%d",
            VirtualAddress,
            PhysicalAddress,
            read_failure,
            write_failure,
            exec_failure);
    }

    /*const bool read_failure = Qualification.ReadAccess && !Qualification.EptReadable;
    const bool write_failure = Qualification.WriteAccess && !Qualification.EptWriteable;
    const bool exec_failure = Qualification.ExecuteAccess && !Qualification.EptExecutable;

    trace_fmt("%p %p, r:%d,w:%d,x:%d",
        VirtualAddress,
        PhysicalAddress,
        read_failure,
        write_failure,
        exec_failure);*/

    /*if(!HyperVisorProtection && IsInAllowedExecuteRange(VirtualAddress))
    {
        QUERY_EPT Query;
        if (gpa2hpa(PhysicalAddress, &Query))
        {
            if (Query.page_size == PAGE_1GB)
            {
                Query.EPDPTE.page1gb.ReadAccess = true;
                Query.EPDPTE.page1gb.WriteAccess = true;
                Query.EPDPTE.page1gb.ExecuteAccess = true;
                Query.EPDPTE.page1gb.UserModeExecuteAccess = true;
                UpdateEptEntry(Query.PEPDPTE, Query.EPDPTE.val, true);
            }
            else if (Query.page_size == PAGE_2MB)
            {
                Query.EPDE.page2mb.ReadAccess = true;
                Query.EPDE.page2mb.WriteAccess = true;
                Query.EPDE.page2mb.ExecuteAccess = true;
                Query.EPDE.page2mb.UserModeExecuteAccess = true;
                UpdateEptEntry(Query.PEPDE, Query.EPDE.val, true);
            }
            else if (Query.page_size == PAGE_4KB)
            {
                Query.EPTE.ReadAccess = true;
                Query.EPTE.WriteAccess = true;
                Query.EPTE.ExecuteAccess = true;
                Query.EPTE.UserModeExecuteAccess = true;
                UpdateEptEntry(Query.PEPTE, Query.EPTE.Flags, true);
            }
            return true;
        }
    }*/
    
    return false;
}

inline auto RemoveAllRemovableEntries()
{
    while (!UnloadReservedPagesQueue.empty())
        ReleasePageByPageNumber(UnloadReservedPagesQueue.dequeue());

    u64 Counter = 0;
    g_EptQueue.remove_if([&](EptHookEntry& Entry) -> bool ainl
        {
            if (!Entry.MarkForDelete)
                return false;

            if (UnloadEntry(&Entry) != EptManagerResponseStatus::Success)
                return false;

            Counter++;
            return true;
        });

    //LOG("Heartbeating");

    HeartbeatAll(EptManagerResponseStatus::Success);

    //LOG("Releasing Splits");

    while (!UnloadReservedPagesQueue.empty())
        ReleasePageByPageNumber(UnloadReservedPagesQueue.dequeue());

    //LOG("UnloadReservedPagesQueue");

    while (!QueueMbPages.empty())
        ReleasePageByPageNumber(QueueMbPages.dequeue().PageNumber);

    //LOG("QueueMbPages");

    while(!QueueGigabytePages.empty())
        ReleasePageByPageNumber(QueueGigabytePages.dequeue().PageNumber);

    //LOG("QueueGigabytePages");

    return Counter;
}

inline auto RemoveSingleEntry(const u64 PageVA)
{
    auto AlignedVa = PageVA & 0xFFFFFFFFFFFFF000;

    for (auto& Entry : g_EptQueue)
    {
        if (Entry.GuestVirtualAddress != AlignedVa)
            continue;

        if (UnloadEntry(&Entry) == EptManagerResponseStatus::Success)
        {
            trace_fmt("Unload Entry Success");
            g_EptQueue.remove(Entry);
            return TRUE;
        }
        return FALSE;
    }
    return FALSE;
}

noinl bool HandleMonitorTrapFlag(PVM_CONTEXT, FIntelCoreData* CoreState)
{
    const auto Entry = CoreState->CurrentEptEntry;

    if (CoreState->WriteMode)
    {
        ApplyNewPatchesEpt(Entry, false);

        CoreState->WriteMode = false;
    }
    else
    {
        EPT_PTE EptPte{
            .Flags = Entry->pte_val
        };
        EptPte.ReadAccess = false;
        EptPte.WriteAccess = false;
        EptPte.ExecuteAccess = true;
        EptPte.UserModeExecuteAccess = true;
        EptPte.PageFrameNumber = Entry->ExecutePage.PageFrameNumber();
        if(const auto EptEntry = Entry->Cast<EptHookEntry>())
            EptEntry->last_pte_value = EptPte.Flags;
        UpdateEptEntry(Entry->ppte, EptPte.Flags, true);
    }
    SetMtfHandler(false, CoreState);
    return true;
}

noinl uint64_t SwapPageFrameNumber(u64 PhysicalDestination, u64 GuestBuffer)
{
    //trace_fmt("SwapPageFrameNumber");

    auto QueryDestOpt = SplitGuestPhysical(PhysicalDestination);
    if (!QueryDestOpt)
    {
        return 0;
    }

    auto& [Dst_QueryResult, Splits, _] = QueryDestOpt.value();

    const auto ReservedPage = AllocPageWithoutReset();

    read_guest_va_arr(GetGuestCr3(), GuestBuffer, ReservedPage.VirtualAddress, PAGE_4KB);

    Dst_QueryResult.EPTE.PageFrameNumber = ReservedPage.PageFrameNumber();
    UpdateEptEntry(Dst_QueryResult.PEPTE, Dst_QueryResult.EPTE.Flags, true, true);
    return 1;
}


noinl EptManagerResponseStatus HyperVCmdReadPhysicalAddress(PVM_CONTEXT VmContext)
{
    auto PhysicalAddress = VmContext->rdx;
    auto Buffer = VmContext->r8;
    auto BufferCount = static_cast<int>(VmContext->r9);
    const auto GuestCR3 = GetGuestCr3();
    const HyperVMemoryPage TempPage{};

    EptManagerResponseStatus Status = EptManagerResponseStatus::Success;
    while(BufferCount > 0)
    {
        const auto ReadCount = min(BufferCount, 0x1000);
        if (!read_guest_pa_arr(PhysicalAddress, TempPage.Buffer(), ReadCount))
            Status = EptManagerResponseStatus::ReadError;
        if(!write_guest_va_arr(GuestCR3, Buffer, TempPage.Buffer(), ReadCount))
            Status = EptManagerResponseStatus::WriteError;
        PhysicalAddress += ReadCount;
        BufferCount -= ReadCount;
        Buffer += ReadCount;
    }

    return Status;
}

noinl EptManagerResponseStatus HyperVCmdWritePhysicalAddress(PVM_CONTEXT VmContext)
{
    auto PhysicalAddress = VmContext->rdx;
    auto Buffer = VmContext->r8;
    auto BufferCount = static_cast<int>(VmContext->r9);
    const auto GuestCR3 = GetGuestCr3();
    const HyperVMemoryPage TempPage{};
    EptManagerResponseStatus Status = EptManagerResponseStatus::Success;

    while(BufferCount > 0)
    {
        const auto ReadCount = min(BufferCount, 0x1000);

        if (!read_guest_va_arr(GuestCR3, Buffer, TempPage.Buffer(), ReadCount))
            Status = EptManagerResponseStatus::ReadError;
        if (!write_guest_pa_arr(PhysicalAddress, TempPage.Buffer(), ReadCount))
            Status = EptManagerResponseStatus::WriteError;

        PhysicalAddress += ReadCount;
        BufferCount -= ReadCount;
        Buffer += ReadCount;
    }

    return Status;
}

noinl EptManagerResponseStatus HyperVCmdWriteVirutalAddress(PVM_CONTEXT VmContext)
{
    auto PhysicalAddress = VmContext->rdx;
    auto Buffer = VmContext->r8;
    auto BufferCount = static_cast<int>(VmContext->r9);
    const auto GuestCR3 = GetGuestCr3();
    const HyperVMemoryPage TempPage{};

    EptManagerResponseStatus Status = EptManagerResponseStatus::Success;

    while (BufferCount > 0)
    {
        const auto ReadCount = min(BufferCount, 0x1000);
        
        if (!read_guest_va_arr(GuestCR3, Buffer, TempPage.Buffer(), ReadCount))
            Status = EptManagerResponseStatus::ReadError;
        if (!write_guest_va_arr(GuestCR3, PhysicalAddress, TempPage.Buffer(), ReadCount))
            Status = EptManagerResponseStatus::WriteError;

        PhysicalAddress += ReadCount;
        BufferCount -= ReadCount;
        Buffer += ReadCount;
    }

    return Status;
}

noinl EptManagerResponseStatus HyperVCmdMemsetVirutalAddress(PVM_CONTEXT VmContext)
{
    auto Buffer = VmContext->rdx;
    auto Value = static_cast<u8>(VmContext->r8);
    auto BufferCount = static_cast<int>(VmContext->r9);
    const auto GuestCR3 = GetGuestCr3();
    EptManagerResponseStatus Status = EptManagerResponseStatus::Success;
    while (BufferCount > 0)
    {
        const auto ReadCount = min(BufferCount, 0x1000);
        if(!memset_guest_va_arr(GuestCR3, Buffer, Value, ReadCount))
            Status = EptManagerResponseStatus::WriteError;
        BufferCount -= ReadCount;
        Buffer += ReadCount;
    }
    return Status;
}


noinl void HyperVGetDebugData(const PVM_CONTEXT VmContext)
{
	const auto GuestVirtualAddress = VmContext->rdx;
    uint64_t TargetPageFrameNumber = 0;
    uint64_t CachedGuestPhysical = 0;
    if(const auto Entry = EptHookEntry::Lookup(GuestVirtualAddress))
    {
        TargetPageFrameNumber = Entry->ExecutePage.PageFrameNumber();
        if(const auto EptEntry = Entry->Cast<EptHookEntry>())
            CachedGuestPhysical = EptEntry->GuestPhysicalAddress;
    }

    VmContext->r8 = CachedGuestPhysical;
    VmContext->rdx = TargetPageFrameNumber;

    auto GuestPhysical = gva2gpa(GetGuestCr3(), GuestVirtualAddress);

    VmContext->rax = GuestPhysical;

    uint64_t CurrentPageFrameNumber = 0;

    QUERY_EPT Query;
    VmContext->r9 = -1;
    if(GuestPhysical && gpa2hpa(GuestPhysical, &Query))
    {
        VmContext->r9 = Query.page_size;
        if (Query.page_size == PAGE_1GB)
        {
            CurrentPageFrameNumber = (u64)Query.EPDPTE.page1gb.PagePhysicalPfn;
        }
    	else if (Query.page_size == PAGE_2MB)
        {
            CurrentPageFrameNumber = (u64)Query.EPDE.page2mb.PagePhysicalPfn;
        }
        else if (Query.page_size == PAGE_4KB)
        {
            CurrentPageFrameNumber = Query.EPTE.PageFrameNumber;
        }
    }
    VmContext->rcx = CurrentPageFrameNumber;
    /*VmContext->r10 = _vmx_vmread(VMCS_CTRL_EPT_POINTER);
    VmContext->r11 = GetCurrentCoreId();*/
}

noinl HvPageInfo_t HyperVGetPageInfo(const PVM_CONTEXT VmContext)
{
    const auto GuestPhysical = gva2gpa(GetGuestCr3(), VmContext->rdx & 0xFFFFFFFFFFFFF000);
    if (!GuestPhysical)
        return HvPageInfo_t{};

    QUERY_EPT Query{};
    if (!gpa2hpa(GuestPhysical, &Query))
        return HvPageInfo_t{};

    HvPageInfo_t Info{ .Flags = 0 };
    switch (Query.page_size)
    {
        case PAGE_1GB:
            Info.ReadAccess = Query.EPDPTE.page1gb.ReadAccess;
            Info.WriteAccess = Query.EPDPTE.page1gb.WriteAccess;
            Info.ExecuteAccess = Query.EPDPTE.page1gb.ExecuteAccess;
            Info.UserModeExecuteAccess = Query.EPDPTE.page1gb.UserModeExecuteAccess;
            Info.Type = 2;
            break;
        case PAGE_2MB:
            Info.ReadAccess = Query.EPDE.page2mb.ReadAccess;
            Info.WriteAccess = Query.EPDE.page2mb.WriteAccess;
            Info.ExecuteAccess = Query.EPDE.page2mb.ExecuteAccess;
            Info.UserModeExecuteAccess = Query.EPDE.page2mb.UserModeExecuteAccess;
            Info.Type = 1;
            break;
        case PAGE_4KB:
            Info.ReadAccess = Query.EPTE.ReadAccess;
            Info.WriteAccess = Query.EPTE.WriteAccess;
            Info.ExecuteAccess = Query.EPTE.ExecuteAccess;
            Info.UserModeExecuteAccess = Query.EPTE.UserModeExecuteAccess;
            Info.Type = 0;
        default:
            break;
    }
    
    return Info;
}

noinl EptManagerResponseStatus MakeExecutable(const PVM_CONTEXT VmContext)
{
    const auto PhysicalAddress = gva2gpa(GetGuestCr3(), VmContext->rdx & 0xFFFFFFFFFFFFF000);
    if (!PhysicalAddress)
        return EptManagerResponseStatus::AddressTranslatorError;

    QUERY_EPT Query;
    if (!gpa2hpa(PhysicalAddress, &Query))
        return EptManagerResponseStatus::AddressTranslatorError;

    if (Query.page_size == PAGE_1GB)
    {
        Query.EPDPTE.page1gb.ReadAccess = true;
        Query.EPDPTE.page1gb.WriteAccess = true;
        Query.EPDPTE.page1gb.ExecuteAccess = true;
        Query.EPDPTE.page1gb.UserModeExecuteAccess = true;
        UpdateEptEntry(Query.PEPDPTE, Query.EPDPTE.val, true, true);
    }
    else if (Query.page_size == PAGE_2MB)
    {
        Query.EPDE.page2mb.ReadAccess = true;
        Query.EPDE.page2mb.WriteAccess = true;
        Query.EPDE.page2mb.ExecuteAccess = true;
        Query.EPDE.page2mb.UserModeExecuteAccess = true;
        UpdateEptEntry(Query.PEPDE, Query.EPDE.val, true, true);
    }
    else if (Query.page_size == PAGE_4KB)
    {
        Query.EPTE.ReadAccess = true;
        Query.EPTE.WriteAccess = true;
        Query.EPTE.ExecuteAccess = true;
        Query.EPTE.UserModeExecuteAccess = true;
        UpdateEptEntry(Query.PEPTE, Query.EPTE.Flags, true, true);
    }
    else
    {
        return EptManagerResponseStatus::UnhandledError;
    }

    return EptManagerResponseStatus::Success;
}

//noinl EptManagerResponseStatus MakeExecutable(const PVM_CONTEXT VmContext)
//{
//    if (auto Data = SplitGuestVirtual(VmContext->rdx & 0xFFFFFFFFFFFFF000))
//    {
//        auto [Query, _, GuestPhysical] = Data.value();
//        Query.EPTE.ExecuteAccess = true;
//        Query.EPTE.UserModeExecuteAccess = true;
//        Query.EPTE.WriteAccess = true;
//        Query.EPTE.ReadAccess = true;
//        UpdateEptEntry(Query.PEPTE, Query.EPTE.Flags, true, true);
//
//        LOG("%d", reinterpret_cast<EPT_PTE*>(MappedHostPhys + Query.PEPTE)->ExecuteAccess);
//        LOG("%d", reinterpret_cast<EPT_PTE*>(MappedHostPhys + Query.PEPTE)->UserModeExecuteAccess);
//
//        return EptManagerResponseStatus::Success;
//    }
//
//    return EptManagerResponseStatus::SplitError;
//}