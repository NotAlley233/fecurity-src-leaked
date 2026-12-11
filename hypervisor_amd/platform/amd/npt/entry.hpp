#pragma once

#ifndef AMD_NPT_ENTRY_HPP
#define AMD_NPT_ENTRY_HPP

#include <stl/fixed_queue.hpp>

#pragma pack(push,1)
struct EptEntryByte
{
    uint16_t Offset : 12 = 0;
    uint8_t Byte = 0;
};
#pragma pack(pop)

using EptPageBuffer = stl::fixed_vector<EptEntryByte, 128>;

enum class ENptEntryType : uint8_t
{
    Unknown = 0,
    Hide,
    FixedBytes
};

class FShadowPdpteTable : public std::array<FReservedPage, 64>
{
public:
    constexpr FShadowPdpteTable() = default;

    void Init();
    void Release() const;
};

class FNptEntry;
//class FNptEntryCorner
//{
//public:
//    FReservedPage ShadowPage = {};
//    u64 VirtualAddress = 0;
//
//    constexpr FNptEntryCorner() = default;
//    explicit FNptEntryCorner(FNptEntry*);
//};


struct FShadowPageNpt
{
    FShadowPageNpt* Next = nullptr;
    FReservedPage ShadowPage = {};
    EptPageBuffer* PageBuffer = nullptr;
    SplitData Split = {};
    u64 GuestVirtualAddress = 0;
    u64 OriginalGuestPageFrameNumber = 0;//40

    u64 GetGuestPageFrameNumber() const
    {
        return Split.GuestPhysical >> PAGE_SHIFT;
    }

    EptPageBuffer& Patches() const
    {
        return *PageBuffer;
    }

    constexpr FShadowPageNpt() = default;

    [[nodiscard]] bool Equal(const u64 CompareVirtualAddress) const
    {
        const auto va_page_align = CompareVirtualAddress & 0xfffffffffffff000;

        return GuestVirtualAddress == va_page_align;
    }

    void Link(FShadowPageNpt* Link)
    {
        auto LastLinked = this;
        while(LastLinked->Next)
            LastLinked = Next;
        LastLinked->Next = Link;
    }

    void Unlink(FShadowPageNpt* Previous) const
    {
        Previous->Next = Next;
    }


    static EptPageBuffer* AllocatePageBuffer();
    void ReleasePageBuffer();

    static FShadowPageNpt* Allocate();
    void Release();

    EptEntryByte* GetPatchByteInfo(const u64 VirtualAddressOrOffset) const
    {
        const auto Aligned = static_cast<uint16_t>(VirtualAddressOrOffset & 0xfff);

        for (auto& Buffer = Patches(); auto& Entry : Buffer)
        {
            if (Entry.Offset == Aligned)
            {
                return &Entry;
            }
        }

        return nullptr;
    }

    EptManagerResponseStatus AddNewPatches(const EptPageBuffer& Buffer);
    EptManagerResponseStatus ApplyChanges();

    void SetNoExecute() const;
};


#pragma clang section bss=".pad"

constexpr size_t PageBufferArrayCount = 64;
inline uint32_t PageBufferArrayCounter = 0;
inline Atomic::Spinlock PageBufferArrayLock{};
inline EptPageBuffer PageBufferArray[PageBufferArrayCount]{};
inline std::bitset<PageBufferArrayCount> PageBufferArraySet{};

constexpr size_t ShadowPageArrayCount = 512;
inline uint32_t ShadowPageArrayCounter = 0;
inline Atomic::Spinlock ShadowPageArrayLock{};
inline FShadowPageNpt ShadowPageArray[ShadowPageArrayCount]{};
inline std::bitset<ShadowPageArrayCount> ShadowPageArraySet{};

#pragma clang section bss=""


inline EptPageBuffer* FShadowPageNpt::AllocatePageBuffer()
{
    PageBufferArrayLock.Lock();
    for (size_t LinkId = 0; LinkId < PageBufferArrayCount; LinkId++)
    {
        const auto PageIndex = (PageBufferArrayCounter++) % PageBufferArrayCount;
        if (!PageBufferArraySet.test(PageIndex))
        {
            PageBufferArraySet.set(PageIndex, true);
            PageBufferArrayLock.Unlock();
            return &PageBufferArray[PageIndex];
        }
    }

    trace_fmt("Buffer Overflow");
    __debugbreak();
    return nullptr;
}

inline void FShadowPageNpt::ReleasePageBuffer()
{
    __memset(PageBuffer, 0, sizeof(EptPageBuffer));
    PageBufferArraySet.set(PageBuffer - &PageBufferArray[0], false);
    PageBuffer = nullptr;
}

inline FShadowPageNpt* FShadowPageNpt::Allocate()
{
    ShadowPageArrayLock.Lock();
    for (size_t LinkId = 0; LinkId < ShadowPageArrayCount; LinkId++)
    {
        const auto PageIndex = (ShadowPageArrayCounter++) % ShadowPageArrayCount;
        if (!ShadowPageArraySet.test(PageIndex))
        {
            ShadowPageArraySet.set(PageIndex, true);
            ShadowPageArrayLock.Unlock();
            return &ShadowPageArray[PageIndex];
        }
    }

    trace_fmt("Buffer Overflow");
    __debugbreak();
    return nullptr;
}

inline void FShadowPageNpt::Release()
{
    __memset(this, 0, sizeof(*this));
    ShadowPageArraySet.set(this - &ShadowPageArray[0], false);
}


class FNptEntry
{
public:
    FShadowPdpteTable ShadowPdpteTable = {};
    u64 ShadowDirBase = 0;
    u64 VisibleDirBase = 0;

    stl::fixed_queue<FReservedPage, 64> PageFlow{};

    ENptEntryType Type = ENptEntryType::Unknown;
    bool MarkForDelete = false;
    FShadowPageNpt* LinkedPage = nullptr;
    FShadowPageNpt* LeftBorder = nullptr;
    FShadowPageNpt* RightBorder = nullptr;
    /*FShadowPageNpt  SelfEmulatorPage;
    FReservedPage   Borders[2];
    SplitData       BordersSplits[2];*/

    FReservedPage AllocPageQueue()
    {
        const auto Result = AllocPage();

        PageFlow.push(Result);

        return Result;
    }
    
    u64 InsertShadowPage(u64 GuestPhysicalAddress, const FReservedPage& Attachment, bool ReadOnCreate);
    u64 InsertShadowPageVirtual(const FAmdCoreData* CoreData, const u64 GuestVirtualAddress, const FReservedPage& Attachment, bool ReadOnCreate);

    void Init(const u64 VisibleDirBase_, const ENptEntryType Type_, const bool MarkForDeleteParam)
    {
        Type = Type_;
        VisibleDirBase = VisibleDirBase_;
        ShadowPdpteTable.Init();
        MarkForDelete = MarkForDeleteParam;
    }

    static FNptEntry* LookupWithLinks(u64 VirtualAddressAligned);
    static FNptEntry* LookupWithBorders(u64 VirtualAddressAligned);

    template<bool VisibleDirBase>
    static FNptEntry* LookupDirBase(u64 DirBase);

    template<bool EqualWithVisibleDirBase>
    [[nodiscard]] bool EqualDirBase(const u64 CompareDirBase) const
    {
        if constexpr (EqualWithVisibleDirBase)
            return VisibleDirBase == CompareDirBase;
        else
            return ShadowDirBase == CompareDirBase;
    }
    
    ainl constexpr FNptEntry() = default;

    [[nodiscard]] FShadowPageNpt* GetLinkByVirtualAddress(const u64 VirtualAddressAligned) const
    {
        for(auto Link = LinkedPage; Link; Link = Link->Next)
        {
            if (Link->GuestVirtualAddress == VirtualAddressAligned)
                return Link;
        }
        return nullptr;
    }


    /*void Release()
    {
        UpdateNptEntry(Split.Query.PEPTE, Split.Query.EPTE.value, true);
        ShadowPdpteTable.Release();
        Type = ENptEntryType::Unknown;

        while (!PageFlow.empty())
        {
            PageFlow.dequeue().Release();
        }
    }*/
};

// Corner Entry Sync
//

#pragma clang section bss=".pad"

inline stl::fixed_vector<FNptEntry, 64> NptEntryTable = {};

#pragma clang section bss=""

#endif