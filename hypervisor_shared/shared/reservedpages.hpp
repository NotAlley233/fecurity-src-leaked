#pragma once

//#include <crt/linked_list.hpp>
//
//using FDoubleLinkedList = double_llist;
//using FDoubleLinkedListHead = double_llist_head;
//
//class FPageDescriptionMap
//{
//	FDoubleLinkedList Link = {};
//public:
//	pb VirtualAddress = nullptr;
//	PTE* Pte = nullptr;
//	u64 PageFrameNumber = NULL;
//
//	constexpr FPageDescriptionMap() = default;
//
//	void RestorePage(bool UpdateTlb, const bool Cleanup) const
//    {
//		//restore pfn
//		if (Pte->pfn != PageFrameNumber) {
//			Pte->pfn = PageFrameNumber;
//			UpdateTlb = true;
//		}
//
//		//flush tlb
//		if (UpdateTlb) {
//			_invlpg(Pte);
//			_invlpg(VirtualAddress);
//		}
//
//		//cleanup page
//		if (Cleanup) {
//			__memzero(VirtualAddress, PAGE_4KB);
//		}
//	}
//};



#if defined(AMD_PLATFORM)
constexpr size_t STReservedPagesCount = 3000;
#elif defined(INTEL_PLATFORM)
constexpr size_t STReservedPagesCount = 1384;
#endif

inline u64 HiddenPagesCounter = 1;
inline u64 HiddenPagesCounterSelf = 1;

inline uint32_t STReservedPagesCounter = 0;

inline std::bitset<STReservedPagesCount> STReservedPagesUsageMap{};

constexpr size_t STReservedPagesBufferSize = STReservedPagesCount * PAGE_4KB;

constexpr int DummyPagesCount = 12;

inline u64 ST_DummyPagePfn/*[DummyPagesCount]*/ = { 0 };

#pragma clang section bss=".pad"

//inline FPageDescriptionMap PagesDescriptionMap[STReservedPagesBufferSize];

alignas(PAGE_4KB) volatile u8 STReservedPagesBuffer[STReservedPagesBufferSize]{ 0 };

alignas(PAGE_4KB) volatile u8 STDummyPage[PAGE_4KB/* * DummyPagesCount*/] = { 0 };

//alignas(PAGE_4KB) volatile u8 DummyPage[PAGE_4KB] = {0};

//inline FDoubleLinkedListHead<FPageDescriptionMap> FreePagesList = {};

#pragma clang section bss=""

u8* DummyPage(int PageIndex)
{
	return const_cast<u8*>(&STDummyPage[0]);//&STDummyPage[PageIndex << 12];
}

inline u64& GetDummyPageFrameNumber(int PageIndex)
{
	return ST_DummyPagePfn;
}

//void InitMemoryPool()
//{
//	//init dlinked list
//	FreePagesList.init();
//
//	//loop pages
//	for (size_t i = 0; i < STReservedPagesBufferSize; ++i)
//	{
//		//get page info
//		auto Ptr = &STReservedPagesBuffer[i * PAGE_4KB];
//		auto PtrPte = MiGetPteAddress(Ptr);
//
//		//set page desc
//		PagesDescriptionMap->VirtualAddress = const_cast<pb>(Ptr);
//		PagesDescriptionMap->Pte = PtrPte;
//		PagesDescriptionMap->PageFrameNumber = PtrPte->pfn;
//
//		//add page to free list
//		FreePagesList.add_tail(&PagesDescriptionMap[i]);
//	}
//}


struct FReservedPage
{
	u64 PageFrameNumber_ : 48 = 0;
    u64 PageNumber : 16 = 0;
	pb VirtualAddress = nullptr;
	//PTE* Pte;
	constexpr FReservedPage() = default;
	FReservedPage(pb VirtualAddress_, u64 PageNumber_, u64 PageFrameNumber) :
		PageFrameNumber_(PageFrameNumber),
		PageNumber(PageNumber_),
		VirtualAddress(VirtualAddress_)
	{
	}

	FReservedPage(pb VirtualAddress_, u64 PageFrameNumber) :
		PageFrameNumber_(PageFrameNumber),
		PageNumber(0xFFFF),
		VirtualAddress(VirtualAddress_)
	{
	}

    [[nodiscard]] u64 PageFrameNumber() const
	{
		return PageFrameNumber_;
	}

    [[nodiscard]] u64 PhysicalAddress() const
    {
		return (u64)PageFrameNumber() << static_cast<u64>(PAGE_SHIFT);
	}

    [[nodiscard]] bool IsStatic() const
	{
		/*if(VirtualAddress > &STReservedPagesBuffer[0] && VirtualAddress < &STReservedPagesBuffer[STReservedPagesBufferSize])
		{
			return false;
		}*/
		return PageNumber == 0xFFFF;
	}

	operator bool() const
	{
		return PageFrameNumber_ != 0;
	}

	uint8_t& operator[](const size_t Index) const
    {
		return VirtualAddress[Index];
	}

	void ReleaseNonStatic() const noexcept;
	void Release() const noexcept;
	
	void CopyFrom(const FReservedPage& Rhs) const
	{
		__memcpy(VirtualAddress, Rhs.VirtualAddress, 0x1000);
	}

	template<class T>
	auto Cast() const
	{
		// ReSharper disable once CppCStyleCast
		return (T*)VirtualAddress;
	}
};

inline Atomic::Spinlock ReservePagesLock{};

//alloc page

noinl FReservedPage AllocPage()
{
	ReservePagesLock.Lock();

	for (size_t i = 0; i < STReservedPagesCount; ++i) {
		const auto PageIndex = (STReservedPagesCounter++) % STReservedPagesCount;
		if (!STReservedPagesUsageMap.test(PageIndex))
		{
			STReservedPagesUsageMap.set(PageIndex, true);
			ReservePagesLock.Unlock();

			auto Block = const_cast<pb>(&STReservedPagesBuffer[PAGE_4KB * PageIndex]);
			const auto Pte = MiGetPteAddress(Block);

			_invlpg(Block);
			_invlpg(Pte);
			__memzero(Block, PAGE_4KB);

			if constexpr (debug_level < debug_mode::allocation)
			{
				trace_fmt("%d", PageIndex);
			}

			return FReservedPage{ Block, PageIndex, Pte->pfn };
		}
	}

	ReservePagesLock.Unlock();

	return {};
}

noinl FReservedPage AllocPageWithoutReset()
{
	ReservePagesLock.Lock();

	for (size_t i = 0; i < STReservedPagesCount; ++i) {
		const auto PageIndex = (STReservedPagesCounter++) % STReservedPagesCount;
		if (!STReservedPagesUsageMap.test(PageIndex))
		{
			STReservedPagesUsageMap.set(PageIndex, true);
			ReservePagesLock.Unlock();

			auto Block = const_cast<pb>(&STReservedPagesBuffer[PAGE_4KB * PageIndex]);

			if constexpr (debug_level < debug_mode::allocation)
			{
				trace_fmt("%d", PageIndex);
			}

			return FReservedPage{ Block, PageIndex, MiGetPteAddress(Block)->pfn };
		}
	}

	ReservePagesLock.Unlock();

	return {};
}

inl void ReleasePageByPageNumber(uint16_t PageNumber)
{
	if (PageNumber < STReservedPagesCount)
	{
		STReservedPagesUsageMap.set(PageNumber, false);

		if constexpr (debug_level < debug_mode::allocation)
		{
			trace_fmt("%d", PageNumber);
		}
	}
}

//free page

inl void FReservedPage::ReleaseNonStatic() const noexcept
{
	ReleasePageByPageNumber(static_cast<uint16_t>(PageNumber));
}

inl void FReservedPage::Release() const noexcept
{
	if (IsStatic())
		return;

	ReleaseNonStatic();
}

noinl bool ReleasePage(u64 page_pfn)
{
	Threading::AutoLock MutexLock(&ReservePagesLock);

	for (size_t i = 0; i < STReservedPagesCount; ++i)
	{
		//auto& page_entry = STReservedPagesBuffer[a];
		if (STReservedPagesUsageMap.test(i)) {
			auto VirtualAddress = &STReservedPagesBuffer[i * PAGE_4KB];
			if (page_pfn == MiGetPteAddress(VirtualAddress)->pfn) {
				STReservedPagesUsageMap.set(i, false);
				return true;
			}
		}
	}

	return false;
}

class HyperVMemoryPage
{
public:
	FReservedPage Result;

	HyperVMemoryPage() : Result(AllocPageWithoutReset()) {}
	~HyperVMemoryPage()
	{
		Result.ReleaseNonStatic();
	}

	HyperVMemoryPage(const HyperVMemoryPage&) = delete;
	HyperVMemoryPage(HyperVMemoryPage&&) = delete;
	HyperVMemoryPage& operator=(HyperVMemoryPage&&) = delete;
	void operator=(const HyperVMemoryPage& Other) = delete;

	operator const FReservedPage&() const
	{
		return Result;
	}

	[[nodiscard]] auto Buffer() const
	{
		return Result.VirtualAddress;
	}

	[[nodiscard]] auto PageFrameNumber() const
	{
		return Result.PageFrameNumber();
	}
};
