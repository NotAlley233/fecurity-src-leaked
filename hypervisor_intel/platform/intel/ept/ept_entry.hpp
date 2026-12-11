#pragma once

#include "platform/intel/memory/paging.hpp"

#include <stl/fixed_vector.hpp>
#include <stl/fixed_queue.hpp>
#include <stl/spinlock.hpp>
#include <stl/threading.hpp>

#pragma pack(push,1)
struct EptEntryByte
{
    uint16_t Offset : 12;
    uint8_t Byte;
};
struct EptStreaming
{
    u8* Buffer;
    u8* ExecuteBuffer;
    uint64_t PageFrameNumber;
    uint16_t Size;
};
#pragma pack(pop)

enum class EptEntryHookType : uint8_t
{
    Unknown,
    FixedBytes,
    Streaming
};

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

using EptPageBuffer = stl::fixed_vector<EptEntryByte, 128>;
struct FSplitResource
{
    u64 OriginalFlags = 0;
    FReservedPage ReservedPage{};
    u64 Reference = 0;
};

struct FSplitResources
{
    FSplitResource _1Gb{};
    FSplitResource _2Mb{};
};

struct EptHookEntryBase
{
    u64 GuestVirtualAddress = 0;
    u64 ppte = 0;
    u64 pte_val = 0;
    u64 readwrite_pfn = 0;
    FReservedPage ExecutePage{};

    template<class TBase = EptHookEntryBase>
    static TBase* Lookup(u64 VirtualAddress);
    template<class TBase = EptHookEntryBase>
    static TBase* Find(u64 VirtualAddress, const FIntelCoreData* CoreData = GetCoreData());

    template<class TBase>
    TBase* Cast() const;

    [[nodiscard]] bool Equal(const u64 CompareVirtualAddress) const
    {
        const auto va_page_align = CompareVirtualAddress & 0xfffffffffffff000;

        return GuestVirtualAddress == va_page_align;
    }

    [[nodiscard]] u64 Map(const u64 VirtualAddress, const FIntelCoreData* CoreData = GetCoreData()) const
    {
        const auto VirtualAddressOffset = VirtualAddress & 0xfff;

        const auto phys_pfn = CoreData->SelfMode ? ExecutePage.PageFrameNumber() : readwrite_pfn;

        return reinterpret_cast<u64>(map_phys_page((phys_pfn << 12) + VirtualAddressOffset));
    }
};

struct EptHookEntry : EptHookEntryBase
{
    u64 GuestPhysicalAddress = 0;
    u64 GuestDirbase = 0;
    u64 last_pte_value = 0;
    u64 orig_pfn = 0;
    FSplitResources SplitResources{};

    union
    {
        EptPageBuffer PatchedBytes{};
        EptStreaming Streaming;
    };

    bool MarkForDelete = false;
    EptEntryHookType Type = EptEntryHookType::Unknown;

    

    //void* Mdl = nullptr;

    /*ainl constexpr EptHookEntry()
    {
        PatchedBytes = {};
    }*/

    void ReleaseSplits(bool AddSplitToReleaseQueue = false);
    void Release(bool AddSplitToReleaseQueue = false);

    bool operator==(const EptHookEntry& v) const
    {
        return GuestVirtualAddress == v.GuestVirtualAddress;
    }

    bool operator==(const uint64_t GuestVirtual) const
    {
        return GuestVirtualAddress == GuestVirtual;
    }

    EptEntryByte* GetPatchByteInfo(const u64 VirtualAddressOrOffset)
    {
        const auto Aligned = static_cast<uint16_t>(VirtualAddressOrOffset & 0xfff);

        for (auto& Entry : PatchedBytes)
        {
            if (Entry.Offset == Aligned)
            {
                return &Entry;
            }
        }

        return nullptr;
    }
};

#pragma pack(push,8)
struct EptEntryManager
{
    uint64_t VirtualAddress;
    bool MarkForDeleteForRequest;
    EptPageBuffer Buffer;
};
#pragma pack(pop)


struct EptEntryStreaming
{
    uint64_t VirtualAddress;
    bool MarkForDeleteForRequest;
    uint8_t BufferSize;
    uint8_t PushGuestBuffer[22];
};

#pragma clang section bss=".pad"

constexpr size_t g_EptQueueSize = 128;
inline stl::fixed_vector<EptHookEntry, g_EptQueueSize> g_EptQueue = {};
inline stl::fixed_vector<EptHookEntryBase, 512> g_EptQueueHidePages = {};

#pragma clang section bss=""

constexpr size_t EntrySize = sizeof(EptHookEntry);
inline u64 GetRemappedEntryVirtualAddress(u64 VirtualAddress, const EptHookEntryBase* Entry = GetCoreData()->CurrentEptEntry)
{
    if (Entry->Equal(VirtualAddress))
    {
        return Entry->Map(VirtualAddress);
    }
    return 0;
}

template<>
inline EptHookEntryBase* EptHookEntryBase::Lookup<EptHookEntryBase>(u64 VirtualAddress)
{
    for (auto& Entry : g_EptQueue)
    {
        if (Entry.Equal(VirtualAddress))
        {
            return &Entry;
        }
    }
    for (auto& Entry : g_EptQueueHidePages)
    {
        if (Entry.Equal(VirtualAddress))
        {
            return &Entry;
        }
    }
    return nullptr;
}

template<>
inline EptHookEntry* EptHookEntryBase::Lookup<EptHookEntry>(u64 VirtualAddress)
{
    for (auto& Entry : g_EptQueue)
    {
        if (Entry.Equal(VirtualAddress))
        {
            return &Entry;
        }
    }
    return nullptr;
}

template<>
inline EptHookEntryBase* EptHookEntryBase::Find<EptHookEntryBase>(const u64 VirtualAddress, const FIntelCoreData* CoreData)
{
    const auto CurrentEptEntry = CoreData->CurrentEptEntry;
    if (CurrentEptEntry && CurrentEptEntry->Equal(VirtualAddress))
    {
        return CurrentEptEntry;
    }
    return Lookup<EptHookEntryBase>(VirtualAddress);
}

template<>
inline EptHookEntry* EptHookEntryBase::Find<EptHookEntry>(const u64 VirtualAddress, const FIntelCoreData* CoreData)
{
    const auto CurrentEptEntry = static_cast<EptHookEntry*>(CoreData->CurrentEptEntry);
    if(CurrentEptEntry && CurrentEptEntry->Equal(VirtualAddress))
    {
        if(CurrentEptEntry >= &g_EptQueue[0] &&
            CurrentEptEntry < &g_EptQueue[g_EptQueueSize])
        return CurrentEptEntry;
    }
    return Lookup<EptHookEntry>(VirtualAddress);
}

template<>
inline EptHookEntry* EptHookEntryBase::Cast<EptHookEntry>() const
{
    if (this >= &g_EptQueue[0] &&
        this < &g_EptQueue[g_EptQueueSize])
        return reinterpret_cast<EptHookEntry*>(const_cast<EptHookEntryBase*>(this));
    return nullptr;
}

#pragma clang section bss=".pad"

inline stl::fixed_queue<uint16_t, 184> UnloadReservedPagesQueue = {};

#pragma pack(push,1)

struct FUnloadPageResource
{
    //uint64_t PageFrameNumber : 52 = 0;
    //uint64_t PageNumber : 12 = 0;
    uint16_t PageNumber = 0;
    constexpr FUnloadPageResource() = default;
    /*constexpr FUnloadPageResource(uint64_t PageFrameNumber_, uint64_t PageNumber_) :
		PageFrameNumber(PageFrameNumber_),
        PageNumber(PageNumber_) {}*/
    constexpr FUnloadPageResource(const FReservedPage& Page) :
        PageNumber(Page.PageNumber) {}

    /*bool operator==(const uint16_t& Cmp) const
    {
        return static_cast<uint16_t>(PageNumber) == Cmp;
    }*/

    bool operator==(const uint64_t& Cmp) const
    {
        return static_cast<uint64_t>(PageNumber) == Cmp;
    }

    bool operator==(const FReservedPage& Cmp) const
    {
        return PageNumber == Cmp.PageNumber;
    }
};

#pragma pack(pop)


inline stl::fixed_queue<FUnloadPageResource, 128> QueueGigabytePages = {};
inline stl::fixed_queue<FUnloadPageResource, 128> QueueMbPages = {};

#pragma clang section bss=""
