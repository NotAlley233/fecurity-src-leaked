#pragma once

#include <stl/fixed_vector.hpp>
#include <optional>

inl void UpdateNpt(u64 Ncr3 = 0) {
    const auto Vmcb = GetVmcb();
    if (Ncr3) {
        Vmcb->ControlArea.NestedPageTableCr3 = Ncr3;
    }
    Vmcb->ControlArea.TlbControl.layout.TlbControl = 1;
    Vmcb->ControlArea.VmcbCleanBits.reset(NP_VMCLEAN_BIT);
}

inline Atomic::Spinlock EptEntrySLock;

inline u64 UpdateNptEntry(const u64 PageDir, const u64 NewPteValue, const bool Update = false, const u64 Ncr3 = 0)
{
    //Threading::AutoLock EntryLock(&EptEntrySLock);

    const auto OldValue = write_pa_atomic64(PageDir, NewPteValue);

    if (Update)
    {
        UpdateNpt(Ncr3);
    }

    return OldValue;
}

struct SplitEntry
{
    PTE Pte;
    u64 Dir;
    u64 OldValue;
};

noinl SplitEntry SplitPAInternal(const PTE& PageEnt, u64 PageDir)
{
    const auto ReservedPage = AllocPage();

    const auto NewPTE = reinterpret_cast<PTE*>(ReservedPage.VirtualAddress);
    for (int i = 0; i < 512; ++i) {
        NewPTE[i].value = PageEnt.value;
        NewPTE[i].large_page = 0;
        NewPTE[i].pfn += i;
    }

    PTE new_ept = PageEnt;
    new_ept.large_page = false;
    new_ept.pfn = ReservedPage.PageFrameNumber();

    return {
        .Pte = PageEnt,
        .Dir = PageDir,
        .OldValue = UpdateNptEntry(PageDir, new_ept.value, true)
    };
}

struct SplitData
{
    QUERY_NPT Query{};
    SplitEntry _1Gb{};
    SplitEntry _2Mb{};
    u64 GuestPhysical = 0;
};

noinl std::optional<SplitData> SplitGuestPhysical(const u64& GuestPhysical)
{
    SplitData Ret{};
    Ret.GuestPhysical = GuestPhysical;

    while(gpa2hpa(GuestPhysical, &Ret.Query))
    {
        if(Ret.Query.page_size == PAGE_1GB)
        {
            trace_fmt("1GB -> 2MB");
            Ret._1Gb = SplitPAInternal(Ret.Query.EPDPTE, Ret.Query.PEPDPTE);
        }
        else if (Ret.Query.page_size == PAGE_2MB)
        {
            trace_fmt("2MB -> 4KB");
            Ret._2Mb = SplitPAInternal(Ret.Query.EPDE, Ret.Query.PEPDE);
        }
        else if (Ret.Query.page_size == PAGE_4KB)
        {
            return Ret;
        }
    }

    return std::nullopt;
}

inl std::optional<SplitData> SplitGuestPhysicalNoAlloc(const u64& GuestPhysical)
{
    QUERY_NPT NptInfo;
    if (!gpa2hpa(GuestPhysical, &NptInfo)) {
        return std::nullopt;
    }

    if (NptInfo.page_size == PAGE_4KB) {
        return SplitData{
            .Query = NptInfo,
            .GuestPhysical = GuestPhysical
        };
    }

    return std::nullopt;
}

inl std::optional<SplitData> SplitGuestVirtual(const FAmdCoreData* CoreData, const u64& VirtualAddress)
{
    const auto GuestPhysical = gva2gpa(CoreData->Cr3, VirtualAddress);
    if (!GuestPhysical)
    {
        trace_fmt("GuestPhysical is null");
        return std::nullopt;
    }

    return SplitGuestPhysical(GuestPhysical);
}

inl std::optional<SplitData> SplitGuestVirtualNoAlloc(const FAmdCoreData* CoreData, const u64& VirtualAddress)
{
    const auto GuestPhysical = gva2gpa(CoreData->Cr3, VirtualAddress);
    if (!GuestPhysical)
    {
        trace_fmt("GuestPhysical is null");
        return std::nullopt;
    }

    return SplitGuestPhysicalNoAlloc(GuestPhysical);
}



struct PhysicalPageSwapper
{
    u64 OriginalHost;
    u64 CurrentHost;
    FReservedPage ReservedPage;
};

inline stl::fixed_vector<PhysicalPageSwapper, 32> GPhysicalPages = {};

noinl unsigned int SwapPageFrameNumber(const u64 PhysicalDestination, const u64 GuestBuffer)
{
    auto QueryDestOpt = SplitGuestPhysical(PhysicalDestination);
    if (!QueryDestOpt)
    {
        FastKill(1);
        return 0;
    }

    auto& [Dst_QueryResult, Dst_Split1Gb, Dst_Split2Mb, _] = QueryDestOpt.value();

    const auto ReservedPage = AllocPage();

    const HyperVMemoryPage TempPage{};

    const auto Vmcb = GetVmcb();

    read_guest_va_arr(Vmcb->Cr3(), GuestBuffer, ReservedPage.VirtualAddress, PAGE_4KB);

    GPhysicalPages.push_back({
        .OriginalHost = Dst_QueryResult.EPTE.pfn,
        .CurrentHost = ReservedPage.PageFrameNumber(),
        .ReservedPage = ReservedPage
    });

    Dst_QueryResult.EPTE.pfn = ReservedPage.PageFrameNumber();

    UpdateNptEntry(Dst_QueryResult.PEPTE, Dst_QueryResult.EPTE.value, true);

    return GPhysicalPages.size();
}

enum class EptManagerResponseStatus : uint64_t
{
    UnhandledError,
    Success,
    InvalidVirtualAddress,
    InvalidParams,
    InvalidArguments,
    PatchedByteBufferOverflow,
    SplitError,
    AddressTranslatorError,
    UnloadedPage,
    AlreadyExists,
    EntryTypeMismatch,
    PageNotFound,
    MethodNotImplemented,
    PageReloaded,
    ReadError,
    WriteError
};

noinl EptManagerResponseStatus HyperVCmdReadPhysicalAddress(PVM_CONTEXT VmContext, const u64 GuestCR3)
{
    auto PhysicalAddress = VmContext->rdx;
    auto Buffer = VmContext->r8;
    auto BufferCount = static_cast<int>(VmContext->r9);
    const HyperVMemoryPage TempPage{};

    EptManagerResponseStatus Status = EptManagerResponseStatus::Success;
    while (BufferCount > 0)
    {
        const auto ReadCount = min(BufferCount, 0x1000);
        if (!read_guest_pa_arr(PhysicalAddress, TempPage.Buffer(), ReadCount))
            Status = EptManagerResponseStatus::ReadError;
        if (!write_guest_va_arr(GuestCR3, Buffer, TempPage.Buffer(), ReadCount))
            Status = EptManagerResponseStatus::WriteError;
        PhysicalAddress += ReadCount;
        BufferCount -= ReadCount;
        Buffer += ReadCount;
    }

    return Status;
}

noinl EptManagerResponseStatus HyperVCmdWritePhysicalAddress(PVM_CONTEXT VmContext, const u64 GuestCR3)
{
    auto PhysicalAddress = VmContext->rdx;
    auto Buffer = VmContext->r8;
    auto BufferCount = static_cast<int>(VmContext->r9);
    const HyperVMemoryPage TempPage{};
    EptManagerResponseStatus Status = EptManagerResponseStatus::Success;

    while (BufferCount > 0)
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

noinl EptManagerResponseStatus HyperVCmdWriteVirutalAddress(PVM_CONTEXT VmContext, const u64 GuestCR3)
{
    auto VirtualAddress = VmContext->rdx;
    auto Buffer = VmContext->r8;
    auto BufferCount = static_cast<int>(VmContext->r9);

    const HyperVMemoryPage TempPage{};
    EptManagerResponseStatus Status = EptManagerResponseStatus::Success;
    while (BufferCount > 0)
    {
        const auto ReadCount = min(BufferCount, 0x1000);
        if (!read_guest_va_arr(GuestCR3, Buffer, TempPage.Buffer(), ReadCount))
            Status = EptManagerResponseStatus::ReadError;
        if (!write_guest_va_arr(GuestCR3, VirtualAddress, TempPage.Buffer(), ReadCount))
            Status = EptManagerResponseStatus::WriteError;

        VirtualAddress += ReadCount;
        BufferCount -= ReadCount;
        Buffer += ReadCount;
    }
    
    return Status;
}

noinl EptManagerResponseStatus HyperVCmdMemsetVirutalAddress(PVM_CONTEXT VmContext, const u64 GuestCR3)
{
    auto Buffer = VmContext->rdx;
    auto Value = static_cast<u8>(VmContext->r8);
    auto BufferCount = static_cast<int>(VmContext->r9);
    EptManagerResponseStatus Status = EptManagerResponseStatus::Success;
    while (BufferCount > 0)
    {
        const auto ReadCount = min(BufferCount, 0x1000);
        if (!memset_guest_va_arr(GuestCR3, Buffer, Value, ReadCount))
            Status = EptManagerResponseStatus::WriteError;
        BufferCount -= ReadCount;
        Buffer += ReadCount;
    }
    return Status;
}
