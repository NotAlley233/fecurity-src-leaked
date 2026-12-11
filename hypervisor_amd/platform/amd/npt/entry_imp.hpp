#pragma once

#ifndef AMD_NPT_ENTRY_IMP_HPP
#define AMD_NPT_ENTRY_IMP_HPP

inl void FShadowPdpteTable::Init()
{
	for (size_t PageIndex = 0; PageIndex < size(); ++PageIndex) {
		operator[](PageIndex) = AllocPage();
	}

	for (size_t TablePageIndex = 0; TablePageIndex < size(); ++TablePageIndex) {
        const auto PdeTable = operator[](TablePageIndex).Cast<PTE>();
		for (size_t PageIndex = 0; PageIndex < 512; ++PageIndex) {
			auto& PdeEntry = PdeTable[PageIndex];
			PdeEntry.user_supervisor = false;
			PdeEntry.present = true;
			PdeEntry.write = true;
			PdeEntry.no_execute = true;
		    PdeEntry.large_page = true;
			PdeEntry.pfn = (TablePageIndex * PAGE_1GB_PFN) + (PageIndex * PAGE_2MB_PFN);
		}
	}
}

inl void FShadowPdpteTable::Release() const
{
	for (size_t PageIndex = 0; PageIndex < size(); ++PageIndex) {
		operator[](PageIndex).Release();
	}
}

inl FNptEntry* FNptEntry::LookupWithLinks(u64 VirtualAddressAligned)
{
    for (auto& Entry : NptEntryTable)
    {
        for (auto Page = Entry.LinkedPage; Page; Page = Page->Next)
        {
            if(Page->GuestVirtualAddress == VirtualAddressAligned)
            {
                return &Entry;
            }
        }
    }
    return nullptr;
}

inl FNptEntry* FNptEntry::LookupWithBorders(u64 VirtualAddressAligned)
{
    for (auto& Entry : NptEntryTable)
    {
        if (Entry.LeftBorder && Entry.LeftBorder->GuestVirtualAddress == VirtualAddressAligned)
        {
            return &Entry;
        }
        if (Entry.RightBorder && Entry.RightBorder->GuestVirtualAddress == VirtualAddressAligned)
        {
            return &Entry;
        }
    }

    return nullptr;
}

template<bool VisibleDirBase>
inl FNptEntry* FNptEntry::LookupDirBase(const u64 DirBase)
{
    for (auto& Entry : NptEntryTable)
    {
        if (Entry.EqualDirBase<VisibleDirBase>(DirBase))
        {
            return &Entry;
        }
    }
    return nullptr;
}

#pragma pack(push,8)
struct EptEntryManager
{
    uint64_t VirtualAddress;
    bool MarkForDeleteForRequest;
    EptPageBuffer Buffer;
};
#pragma pack(pop)


//noinl EptManagerResponseStatus HeartBitEntry(const FNptEntry* Entry, const EptEntryManager& InParams, const u64 GuestCr3)
//{
//    const auto GuestPhysical = gva2gpa(GuestCr3, InParams.VirtualAddress);
//    if (!GuestPhysical)
//    {
//        trace_fmt("GuestPhysical is null");
//
//        return EptManagerResponseStatus::AddressTranslatorError;
//    }
//
//    QUERY_NPT QueryResult{};
//    while (true)
//    {
//        if (const pv PhysicalAddress = gpa2hpa(GuestPhysical, &QueryResult); !PhysicalAddress)
//        {
//            return EptManagerResponseStatus::SplitError;
//        }
//        if (QueryResult.page_size == PAGE_1GB)
//        {
//            return EptManagerResponseStatus::UnloadedPage;
//        }
//        if (QueryResult.page_size == PAGE_2MB)
//        {
//            return EptManagerResponseStatus::UnloadedPage;
//        }
//        break;
//    }
//
//    if (QueryResult.EPTE.pfn == Entry->Split.Query.EPTE.pfn)
//    {
//        return EptManagerResponseStatus::Success;
//    }
//
//    return EptManagerResponseStatus::UnloadedPage;
//}
//
//noinl EptManagerResponseStatus AddNewPatches(FNptEntry* Entry, const EptEntryManager& InParams)
//{
//    for (auto& NewPatch : InParams.Buffer)
//    {
//        if (const auto InfoForUpdate = Entry->GetPatchByteInfo(NewPatch.Offset))
//        {
//            InfoForUpdate->Byte = NewPatch.Byte;
//            continue;
//        }
//
//        const auto ShadowPage = Entry->GetShadowPage(InParams.VirtualAddress);
//
//        if (ShadowPage->PatchedBytes.size() == 128)
//            return EptManagerResponseStatus::PatchedByteBufferOverflow;
//
//        ShadowPage->PatchedBytes.push_back(NewPatch);
//    }
//
//    return EptManagerResponseStatus::Success;
//}
//
//noinl EptManagerResponseStatus ApplyNewPatchesNpt(const FNptEntry* Entry, FShadowPageNpt* ShadowPage)
//{
//    switch (Entry->Type)
//    {
//    case ENptEntryType::FixedBytes:
//        for (auto [Offset, Byte] : ShadowPage->PatchedBytes)
//        {
//            ShadowPage->Page[Offset] = Byte;
//        }
//        break;
//    case ENptEntryType::Streaming:
//        for (uint16_t ByteIndex = 0; ByteIndex < ShadowPage->Streaming.Size; ByteIndex++)
//        {
//            ShadowPage->Page[ByteIndex] = ShadowPage->Streaming.Buffer[ByteIndex];
//        }
//        break;
//    case ENptEntryType::Hide:
//        break;
//    }
//
//    return EptManagerResponseStatus::Success;
//}




inline Atomic::Spinlock NptLock = {};

//noinl EptManagerResponseStatus MoveCornerPageToShadowPage(
//    FNptEntry* Entry,
//    const EptEntryManager& InParams)
//{
//    const auto CornerIndex = Entry->Corners[0].EqualAligned(InParams.VirtualAddress) ? 0 : 1;
//    auto& Corner = Entry->Corners[CornerIndex];
//
//    FShadowPageNpt NewShadowPage;
//    NewShadowPage.Page = Corner.Page;
//    NewShadowPage.VirtualAddress = Corner.VirtualAddress;
//    NewShadowPage.PatchedBytes = InParams.Buffer;
//
//    Entry->ShadowPages.push_back(NewShadowPage);
//
//    Corner = {};
//
//    return ApplyNewPatchesNpt(Entry, &Entry->ShadowPages.back());
//}

//noinl EptManagerResponseStatus UpdateEntryPageBuffer(
//    FNptEntry* Entry,
//    const EptEntryManager& InParams,
//    const u64 GuestCr3,
//    FShadowPageNpt* ShadowPage)
//{
//    if (Entry->Type != ENptEntryType::FixedBytes)
//    {
//        return EptManagerResponseStatus::EntryTypeMismatch;
//    }
//
//    EptManagerResponseStatus HeartBitStatus = HeartBitEntry(Entry, InParams, GuestCr3);
//
//    if (HeartBitStatus != EptManagerResponseStatus::UnloadedPage &&
//        HeartBitStatus != EptManagerResponseStatus::Success)
//        return HeartBitStatus;
//
//    if (HeartBitStatus == EptManagerResponseStatus::Success)
//    {
//        HeartBitStatus = AddNewPatches(Entry, InParams);
//
//        if (HeartBitStatus != EptManagerResponseStatus::Success)
//            return HeartBitStatus;
//
//        return ApplyNewPatchesNpt(Entry, ShadowPage);
//    }
//
//    Entry->Release();
//
//    return EptManagerResponseStatus::UnhandledError;
//}

//noinl EptManagerResponseStatus InstallNpt(const FAmdCoreData* CoreData, Svm::Vmcb* Vmcb, u64 InParamsVirtualAddress)
//{
//    Threading::AutoLock LockEpt(&NptLock);
//
//    const auto GuestCr3 = CoreData->Cr3;
//
//    EptEntryManager InParams;
//    read_guest_va_arr(GuestCr3, InParamsVirtualAddress, &InParams, sizeof(EptEntryManager));
//
//    if (!InParams.VirtualAddress)
//    {
//        trace_fmt("VirtualAddress is null");
//        return EptManagerResponseStatus::InvalidVirtualAddress;
//    }
//
//    auto Entry = FNptEntry::LookupWithCorners(InParams.VirtualAddress);
//    if (Entry)
//    {
//        if(const auto ShadowPage = Entry->GetShadowPage(InParams.VirtualAddress))
//        {
//            return UpdateEntryPageBuffer(Entry, InParams, GuestCr3, ShadowPage);
//        }
//
//        return MoveCornerPageToShadowPage(Entry, InParams);
//    }
//
//    const auto QueryResultOpt = SplitGuestVirtual(CoreData, InParams.VirtualAddress);
//    if (!QueryResultOpt)
//    {
//        return EptManagerResponseStatus::AddressTranslatorError;
//    }
//
//    trace_fmt("Creating new FNptEntry");
//    
//    Entry = &NptEntryTable.allocate();
//    Entry->Init(
//        Vmcb->NestedPageTableCr3(),
//        ENptEntryType::FixedBytes, 
//        InParams.MarkForDeleteForRequest);
//
//    trace_fmt("Init FNptEntry Success");
//
//    Entry->Split = QueryResultOpt.value();
//    Entry->GuestPageFrameNumber = Entry->Split.GuestPhysical >> PAGE_SHIFT;
//
//    const auto& [Query, _1Gb, _2Mb, GuestPhysical] = Entry->Split;
//
//    auto& NewShadowPage = Entry->ShadowPages.allocate();
//    NewShadowPage.Page = Entry->AllocPageQueue();
//    NewShadowPage.VirtualAddress = InParams.VirtualAddress;
//    NewShadowPage.PatchedBytes = InParams.Buffer;
//
//    const auto NewPml4Page = Entry->AllocPageQueue();
//    const auto NewPdptPage = Entry->AllocPageQueue();
//
//    const auto NewPml4 = NewPml4Page.Cast<PTE>();
//    const auto NewPdpt = NewPdptPage.Cast<PTE>();
//
//    const auto& ShadowPdpteTable = Entry->ShadowPdpteTable;
//
//    for (size_t TableIndex = 0; TableIndex < ShadowPdpteTable.size(); ++TableIndex) {
//        NewPdpt[TableIndex].present = true;
//        NewPdpt[TableIndex].write = true;
//        NewPdpt[TableIndex].user_supervisor = false;
//        NewPdpt[TableIndex].no_execute = false;
//        NewPdpt[TableIndex].pfn = ShadowPdpteTable[TableIndex].PageFrameNumber();
//    }
//
//    NewPml4->present = true;
//    NewPml4->write = true;
//    NewPml4->user_supervisor = false;
//    NewPml4->no_execute = false;
//    NewPml4->pfn = NewPdptPage.PageFrameNumber();
//
//    Entry->ShadowDirBase = NewPml4Page.PhysicalAddress();
//
//    trace_fmt("Inserting ShadowPage");
//
//    Entry->InsertShadowPage(GuestPhysical, NewShadowPage.Page, true);
//
//    trace_fmt("Applying ShadowPage patches");
//
//    const auto Status = ApplyNewPatchesNpt(Entry, &NewShadowPage);
//
//    if(Status == EptManagerResponseStatus::Success)
//    {
//        trace_fmt("Setting No Execute");
//
//        auto NewPte = Query.EPTE;
//        NewPte.no_execute = true;
//        UpdateNptEntry(Query.PEPTE, NewPte.value, true);
//
//        return EptManagerResponseStatus::Success;
//    }
//
//    return Status;
//}


inline EptManagerResponseStatus FShadowPageNpt::AddNewPatches(const EptPageBuffer& Buffer)
{
    if (PageBuffer == nullptr)
    {
        PageBuffer = AllocatePageBuffer();
    }

    /*if(Patches().empty())
    {
        Patches() = Buffer;
        return EptManagerResponseStatus::Success;
    }*/

    for (auto& NewPatch : Buffer)
    {
        trace_fmt("%p -> %X", GuestVirtualAddress + NewPatch.Offset, NewPatch.Byte);

        if (const auto InfoForUpdate = GetPatchByteInfo(NewPatch.Offset))
        {
            InfoForUpdate->Byte = NewPatch.Byte;
            continue;
        }

        if (Patches().size() == 128)
            return EptManagerResponseStatus::PatchedByteBufferOverflow;

        Patches().push_back(NewPatch);
    }

    return EptManagerResponseStatus::Success;
}

inline void FShadowPageNpt::SetNoExecute() const
{
    const auto& [Query, _1Gb, _2Mb, GuestPhysical] = Split;
    auto NewPte = Query.EPTE;
    NewPte.no_execute = true;
    UpdateNptEntry(Query.PEPTE, NewPte.value, true);
}

EptManagerResponseStatus FShadowPageNpt::ApplyChanges()
{
    if(auto Patches = PageBuffer)
    {
        for (auto [Offset, Byte] : *Patches)
        {
            ShadowPage[Offset] = Byte;
        }
    }
    return EptManagerResponseStatus::Success;
}

noinl EptManagerResponseStatus InstallNpt(const FAmdCoreData* CoreData, Svm::Vmcb* Vmcb, u64 InParamsVirtualAddress)
{
    Threading::AutoLock LockEpt(&NptLock);

    const auto GuestCr3 = CoreData->Cr3;

    EptEntryManager InParams;
    read_guest_va_arr(GuestCr3, InParamsVirtualAddress, &InParams, sizeof(EptEntryManager));

    if (!InParams.VirtualAddress)
    {
        trace_fmt("VirtualAddress is null");
        return EptManagerResponseStatus::InvalidVirtualAddress;
    }

    trace_fmt("%p", InParams.VirtualAddress);

    auto Entry = FNptEntry::LookupWithBorders(InParams.VirtualAddress);
    if(Entry)
    {
        if (Entry->LeftBorder &&
            Entry->LeftBorder->GuestVirtualAddress == InParams.VirtualAddress)
        {
            trace_fmt("Expanding Left Border");

            const auto Link = Entry->LeftBorder;

            Entry->LinkedPage->Link(Link);

            if (const auto LeftBorderSplit =
                SplitGuestVirtual(CoreData, InParams.VirtualAddress - 0x1000);
                LeftBorderSplit.has_value())
            {
                const auto LeftBorder = FShadowPageNpt::Allocate();
                Entry->LeftBorder = LeftBorder;
                LeftBorder->GuestVirtualAddress = InParams.VirtualAddress - 0x1000;
                LeftBorder->Split = LeftBorderSplit.value_or(SplitData{});
                LeftBorder->ShadowPage = AllocPage();
                LeftBorder->OriginalGuestPageFrameNumber =
                    Entry->InsertShadowPage(
                        LeftBorder->Split.GuestPhysical, 
                        LeftBorder->ShadowPage, true);
            }
            else
            {
                Entry->LeftBorder = nullptr;
            }

            Link->AddNewPatches(InParams.Buffer);
            Link->ApplyChanges();
            Link->SetNoExecute();
            return EptManagerResponseStatus::Success;
        }

        trace_fmt("Expanding Right Border");

        const auto Link = Entry->RightBorder;

        Entry->LinkedPage->Link(Link);

        if (const auto RightBorderSplit =
                SplitGuestVirtual(CoreData, InParams.VirtualAddress + 0x1000);
            RightBorderSplit.has_value())
        {
            const auto RightBorder = FShadowPageNpt::Allocate();
            Entry->RightBorder = RightBorder;
            RightBorder->GuestVirtualAddress = InParams.VirtualAddress + 0x1000;
            RightBorder->Split = RightBorderSplit.value_or(SplitData{});
            RightBorder->ShadowPage = AllocPage();
            RightBorder->OriginalGuestPageFrameNumber =
                Entry->InsertShadowPage(
                    RightBorder->Split.GuestPhysical,
                    RightBorder->ShadowPage, true);
        }
        else
        {
            Entry->RightBorder = nullptr;
        }

        Link->AddNewPatches(InParams.Buffer);
        Link->ApplyChanges();
        Link->SetNoExecute();
        return EptManagerResponseStatus::Success;
    }

    Entry = FNptEntry::LookupWithLinks(InParams.VirtualAddress);
    if (Entry)
    {
        trace_fmt("Applying new patches to links");

        const auto LinkedPage = Entry->GetLinkByVirtualAddress(InParams.VirtualAddress);

        LinkedPage->AddNewPatches(InParams.Buffer);
        LinkedPage->ApplyChanges();
        LinkedPage->SetNoExecute();

        return EptManagerResponseStatus::Success;
    }

    const auto QueryResultOpt = SplitGuestVirtual(CoreData, InParams.VirtualAddress);
    if (!QueryResultOpt.has_value())
    {
        trace_fmt("Split Error");

        return EptManagerResponseStatus::AddressTranslatorError;
    }

    trace_fmt("Creating new FNptEntry");

    Entry = &NptEntryTable.allocate();
    Entry->Init(
        Vmcb->NestedPageTableCr3(),
        ENptEntryType::FixedBytes,
        InParams.MarkForDeleteForRequest);


    trace_fmt("Init FNptEntry Success");

    const auto LinkedPage = FShadowPageNpt::Allocate();

    Entry->LinkedPage = LinkedPage;
    LinkedPage->GuestVirtualAddress = InParams.VirtualAddress;
    LinkedPage->Split = QueryResultOpt ? QueryResultOpt.value() : SplitData{};
    LinkedPage->ShadowPage = AllocPage();
    LinkedPage->AddNewPatches(InParams.Buffer);

    const auto NewPml4Page = Entry->AllocPageQueue();
    const auto NewPdptPage = Entry->AllocPageQueue();

    const auto NewPml4 = NewPml4Page.Cast<PTE>();
    const auto NewPdpt = NewPdptPage.Cast<PTE>();

    const auto& ShadowPdpteTable = Entry->ShadowPdpteTable;

    for (size_t TableIndex = 0; TableIndex < ShadowPdpteTable.size(); ++TableIndex) {
        NewPdpt[TableIndex].present = true;
        NewPdpt[TableIndex].write = true;
        NewPdpt[TableIndex].user_supervisor = false;
        NewPdpt[TableIndex].no_execute = false;
        NewPdpt[TableIndex].pfn = ShadowPdpteTable[TableIndex].PageFrameNumber();
    }

    NewPml4->present = true;
    NewPml4->write = true;
    NewPml4->user_supervisor = false;
    NewPml4->no_execute = false;
    NewPml4->pfn = NewPdptPage.PageFrameNumber();

    Entry->ShadowDirBase = NewPml4Page.PhysicalAddress();
    
    LinkedPage->OriginalGuestPageFrameNumber =
        Entry->InsertShadowPage(LinkedPage->Split.GuestPhysical, LinkedPage->ShadowPage, true);

    LinkedPage->ApplyChanges();

    if(const auto LeftBorderSplit = 
        SplitGuestVirtual(CoreData, InParams.VirtualAddress - 0x1000);
        LeftBorderSplit.has_value())
    {
        const auto LeftBorder = FShadowPageNpt::Allocate();
        Entry->LeftBorder = LeftBorder;
        LeftBorder->GuestVirtualAddress = InParams.VirtualAddress - 0x1000;
        LeftBorder->Split = LeftBorderSplit.value_or(SplitData{});
        LeftBorder->ShadowPage = AllocPage();
        LeftBorder->OriginalGuestPageFrameNumber =
            Entry->InsertShadowPage(LeftBorder->Split.GuestPhysical, LeftBorder->ShadowPage, true);
    }

    if (const auto RightBorderSplit =
        SplitGuestVirtual(CoreData, InParams.VirtualAddress + 0x1000);
        RightBorderSplit.has_value())
    {
        const auto RightBorder = FShadowPageNpt::Allocate();
        Entry->RightBorder = RightBorder;
        RightBorder->GuestVirtualAddress = InParams.VirtualAddress + 0x1000;
        RightBorder->Split = RightBorderSplit.value_or(SplitData{});
        RightBorder->ShadowPage = AllocPage();
        RightBorder->OriginalGuestPageFrameNumber =
            Entry->InsertShadowPage(RightBorder->Split.GuestPhysical, RightBorder->ShadowPage, true);
    }
    
    LinkedPage->SetNoExecute();
    return EptManagerResponseStatus::Success;
}

noinl u64 FNptEntry::InsertShadowPage(u64 GuestPhysicalAddress, const FReservedPage& Attachment, bool ReadOnCreate)
{
    const VIRT_ADDR GuestPhysicalVirtual = {
        .value = GuestPhysicalAddress
    };

    auto& CurrentPml4 = TranslatePhys<PTE>(ShadowDirBase)[0];
    auto& CurrentPdpt = TranslatePhys<PTE>(CurrentPml4.to_phys())[GuestPhysicalVirtual.pdpt_index];

    //alloc new pd
    if (CurrentPdpt.prot_key_indx == 0) {
        AllocPage();
        const auto NewPd = AllocPageQueue();
        read_pa_arr(CurrentPdpt.to_phys(), NewPd.VirtualAddress, PAGE_4KB);
        CurrentPdpt.pfn = NewPd.PageFrameNumber();
        CurrentPdpt.prot_key_indx = 1;
        UpdateNpt();
    }

    auto& CurPd = TranslatePhys<PTE>(CurrentPdpt.to_phys())[GuestPhysicalVirtual.pd_index];
    
    PTE* NewPte;
    if (CurPd.large_page == 1)
    {
        const auto NewPt = AllocPageQueue();
        const auto PtArr = NewPt.Cast<PTE>();
        for (int PtIndex = 0; PtIndex < 512; ++PtIndex) {
            PtArr[PtIndex].present = PtArr[PtIndex].write = true;
            PtArr[PtIndex].user_supervisor = false;
            PtArr[PtIndex].no_execute = true;
            PtArr[PtIndex].pfn = CurPd.pfn + PtIndex;
        }

        //update pde 2mb -> 512 * 4kb
        CurPd.pfn = NewPt.PageFrameNumber();
        CurPd.large_page = false;
        CurPd.no_execute = false;
        UpdateNpt();

        //set ptr
        NewPte = &PtArr[GuestPhysicalVirtual.pt_index];
    }

    else {
        NewPte = &TranslatePhys<PTE>(CurPd.to_phys())[GuestPhysicalVirtual.pt_index];
    }

    //alloc new shadow page

    const auto PreviousPageFrameNumber = NewPte->pfn;

    if (ReadOnCreate) {
        const HyperVMemoryPage TempPage;
        read_pa_arr(NewPte->to_phys(), TempPage.Buffer(), PAGE_4KB);
        write_pa_arr(Attachment.PhysicalAddress(), TempPage.Buffer(), PAGE_4KB);
    }
    NewPte->pfn = Attachment.PageFrameNumber();
    NewPte->no_execute = false;

    return PreviousPageFrameNumber;
}

inline u64 FNptEntry::InsertShadowPageVirtual(const FAmdCoreData* CoreData, const u64 GuestVirtualAddress, const FReservedPage& Attachment, bool ReadOnCreate)
{
    return InsertShadowPage(gva2gpa(CoreData->Cr3, GuestVirtualAddress), Attachment, ReadOnCreate);
}

#endif
