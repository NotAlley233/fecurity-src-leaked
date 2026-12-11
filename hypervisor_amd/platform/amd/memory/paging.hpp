#pragma once


#ifndef AMD_PAGING_HPP
#define AMD_PAGING_HPP

typedef union _VIRTUAL_ADDRESS
{
	ULONG64 Value;

	struct
	{
		ULONG64 Offset4KB : 12;
		ULONG64 IndexPT : 9;
		ULONG64 IndexPD : 9;
		ULONG64 IndexPDPT : 9;
		ULONG64 IndexPML4 : 9;
		ULONG64 IndexPML5 : 9;
		ULONG64 SignExtend : 7;
	};

	struct
	{
		ULONG64 Offset2MB : 21;
		ULONG64 : 43;
	};

	struct
	{
		ULONG64 Offset1GB : 30;
		ULONG64 : 34;
	};

} VIRTUAL_ADDRESS, * PVIRTUAL_ADDRESS;


inl u64 ShiftPhysical(u64 Pfn)
{
	return Pfn << PAGE_SHIFT;
}

typedef struct _QUERY_PTE
{
	u64 page_size;

	PTE PML4E;
	ULONG64 pPML4E;

	PTE PDPTE;
	ULONG64 pPDPTE;

	PTE PDE;
	ULONG64 pPDE;

	PTE PTE;
	ULONG64 pPTE;
} QUERY_PTE, * PQUERY_PTE;

inline bool read_pa_arr(const u64 PhysAddress, const pv Buffer, const size_t Size)
{
	/*const auto full_phys_addr = MappedHostPhys + PhysAddress;
	if ((full_phys_addr + Size) > MappedHostPhysEnd) {
		trace_fmt("RPA %p", PhysAddress);
	}*/
	__memcpy(Buffer, MappedHostPhys + PhysAddress, Size);
	return true;
}

inline bool write_pa_arr(const u64 PhysAddress, const pv Buffer, const size_t Size)
{
	/*const auto full_phys_addr = MappedHostPhys + PhysAddress;
	if ((full_phys_addr + Size) > MappedHostPhysEnd) {
		trace_fmt("WPA %p", PhysAddress);
	}*/
	__memcpy(MappedHostPhys + PhysAddress, Buffer, Size);
	return true;
}

inline bool memset_pa_arr(const u64 PhysAddress, const u8 Value, const size_t Size)
{
	/*const auto full_phys_addr = MappedHostPhys + PhysAddress;
	if ((full_phys_addr + Size) > MappedHostPhysEnd) {
		trace_fmt("WPA %p", PhysAddress);
	}*/
	__memset(MappedHostPhys + PhysAddress, Value, Size);
	return true;
}

inline u64 write_pa_atomic64(const u64 PhysAddress, const u64 Val)
{
	union
	{
		u64 Input;
		i64 Output;
	} u;
	u.Input = Val;
	const i64 OldValue = _InterlockedExchange64(reinterpret_cast<volatile i64*>(MappedHostPhys + PhysAddress), u.Output);
	u.Output = OldValue;
	return u.Input;
}


template <typename T, typename A>
inline T read_pa(A PhysAddress) {
	T Data{};
	read_pa_arr((u64)PhysAddress, &Data, sizeof(T));
	return Data;
}

template <typename T, typename A>
inline bool write_pa(T PhysAddress, A Data) {
	write_pa_arr((u64)PhysAddress, &Data, sizeof(A));
	return true;
}

noinl pv gpa2hpa(u64 PhyicalAddress, QUERY_NPT* NptInfo = nullptr)
{
	const VIRTUAL_ADDRESS GuestPhysical{ .Value = PhyicalAddress };

	const PTE NestedPageTable = { .value = GetVmcb()->ControlArea.NestedPageTableCr3 & ~0xf };

	const auto& PML4E = 
		reinterpret_cast<PTE*>(MappedHostPhys + ShiftPhysical(NestedPageTable.pfn))[GuestPhysical.IndexPML4];

	//query pml4e
	if (!PML4E.present || !PML4E.pfn) 
	{
		return nullptr;
	}

	//save pml4e
	if (NptInfo) {
		NptInfo->PEPML4E = reinterpret_cast<ULONG64>(&PML4E) - MappedHostPhysAsU64;
		NptInfo->EPML4E.value = PML4E.value;
	}

	//query pdpte
	const auto& Pdpte =
		reinterpret_cast<PTE*>(MappedHostPhys + ShiftPhysical(PML4E.pfn))[GuestPhysical.IndexPDPT];

	if (!Pdpte.present || !Pdpte.pfn) {
		return nullptr;
	}

	//save pdpte
	if (NptInfo) {
		NptInfo->PEPDPTE = reinterpret_cast<ULONG64>(&Pdpte) - MappedHostPhysAsU64;
		NptInfo->EPDPTE.value = Pdpte.value;
	}

	//is 1gb page
	if (Pdpte.large_page)
	{
		if (NptInfo) {
			NptInfo->page_size = PAGE_1GB;
		}
		
		return reinterpret_cast<pv>(((u64)Pdpte.pfn * PAGE_4KB) + GuestPhysical.Offset1GB);
	}

	//query pde
	const auto& Pde =
		reinterpret_cast<PTE*>(MappedHostPhys + ShiftPhysical(Pdpte.pfn))[GuestPhysical.IndexPD];
	
	if (!Pde.present || !Pde.pfn) {
		return nullptr;
	}

	//save pde
	if (NptInfo) {
		NptInfo->PEPDE = reinterpret_cast<ULONG64>(&Pde) - MappedHostPhysAsU64;
		NptInfo->EPDE.value = Pde.value;
	}

	//is 2mb page
	if (Pde.large_page)
	{
		if (NptInfo) {
			NptInfo->page_size = PAGE_2MB;
		}

		return reinterpret_cast<pv>(((u64)Pde.pfn * PAGE_4KB) + GuestPhysical.Offset2MB);
	}

	//query pte
	const auto& Pte =
		reinterpret_cast<PTE*>(MappedHostPhys + ShiftPhysical(Pde.pfn))[GuestPhysical.IndexPT];
	
	if (!Pte.present || !Pte.pfn) {
		return nullptr;
	}

	//save pte
	if (NptInfo) {
		NptInfo->PEPTE = reinterpret_cast<ULONG64>(&Pte) - MappedHostPhysAsU64;
		NptInfo->EPTE.value = Pte.value;
		NptInfo->page_size = PAGE_4KB;
	}

	//is 4kb page
	return reinterpret_cast<pv>(((u64)Pte.pfn * PAGE_4KB) + GuestPhysical.Offset4KB);
}

inl bool read_guest_pa_arr(u64 Address, pv Buffer, int Size)
{
	SIZE_T CurOffset = 0;
	int TotalSize = Size;

	while (TotalSize)
	{
		const auto HostPhys = reinterpret_cast<u64>(gpa2hpa(Address + CurOffset));
		if (!HostPhys) {
			return false;
		}

		const int ReadSize = min(0x1000 - (HostPhys & 0xFFF), TotalSize);
		if (!read_pa_arr(HostPhys, reinterpret_cast<pv>(reinterpret_cast<u64>(Buffer) + CurOffset), ReadSize))
			return false;

		TotalSize -= ReadSize;
		CurOffset += ReadSize;
	}

	return true;
}

inl bool write_guest_pa_arr(u64 Address, pv Buffer, int Size)
{
	SIZE_T CurOffset = 0;
	int TotalSize = Size;

	while (TotalSize)
	{
		auto host_phys = (u64)gpa2hpa(Address + CurOffset);
		if (!host_phys) {
			return false;
		}

		const u32 ReadSize = min(0x1000 - (host_phys & 0xFFF), TotalSize);

		if (!write_pa_arr(host_phys, reinterpret_cast<pv>(reinterpret_cast<u64>(Buffer) + CurOffset), ReadSize))
			return false;

		TotalSize -= ReadSize;
		CurOffset += ReadSize;
	}

	return true;
}

template <typename T, typename A>
inl T read_guest_pa(A PhysAddress)
{
	T Data{};
	if (!read_guest_pa_arr((u64)PhysAddress, &Data, sizeof(T))) {
		return T{};
	}

	return Data;
}

//guest virtual
noinl u64 gva2gpa(u64 GuestDirBase, u64 Address, QUERY_PTE* PagingData = nullptr)
{
	PTE CR3{ GuestDirBase & ~0xf };
	VIRTUAL_ADDRESS VirtualAddress{ Address };

	//query pml4e
	auto phys_pml4e = ((u64)CR3.pfn << 12) + (u64)(8 * VirtualAddress.IndexPML4);
	auto pml4e = read_guest_pa<PTE>(phys_pml4e);
	if (!pml4e.present || !pml4e.pfn)
	{
		return NULL;
	}

	//save pml4e
	if (PagingData) {
		PagingData->pPML4E = phys_pml4e;
		PagingData->PML4E.value = pml4e.value;
	}

	//query pdpte
	auto phys_pdpte = ((u64)pml4e.pfn << 12) + (u64)(8 * VirtualAddress.IndexPDPT);
	auto pdpte = read_guest_pa<PTE>(phys_pdpte);
	if (!pdpte.present || !pdpte.pfn) {
		return NULL;
	}

	//save pdpte
	if (PagingData) {
		PagingData->pPDPTE = phys_pdpte;
		PagingData->PDPTE.value = pdpte.value;
	}

	//is 1gb page
	if (pdpte.large_page)
	{
		return ((u64)pdpte.pfn * PAGE_4KB) + VirtualAddress.Offset1GB;
	}

	//query pde
	auto phys_pde = ((u64)pdpte.pfn << 12) + (u64)(8 * VirtualAddress.IndexPD);
	auto pde = read_guest_pa<PTE>(phys_pde);
	if (!pde.present || !pde.pfn) {
		return NULL;
	}

	//save pde
	if (PagingData) {
		PagingData->pPDE = phys_pde;
		PagingData->PDE.value = pde.value;
	}

	//is 2mb page
	if (pde.large_page) {
		return (((u64)pde.pfn * PAGE_4KB) + VirtualAddress.Offset2MB);
	}

	//query pte
	auto phys_pte = ((u64)pde.pfn << 12) + (u64)(8 * VirtualAddress.IndexPT);
	auto pte = read_guest_pa<PTE>(phys_pte);
	if (!pte.present || !pte.pfn) {
		return NULL;
	}

	//save pte
	if (PagingData) {
		PagingData->pPTE = phys_pte;
		PagingData->PTE.value = pte.value;
	}

	//is 4kb page
	return (((u64)pte.pfn * PAGE_4KB) + VirtualAddress.Offset4KB);
}

u64 gva2hpa(const u64 cr3, const u64 va)
{
	auto GuestPhysical = gva2gpa(cr3, va);
	if (!GuestPhysical) {
		return 0;
	}

	QUERY_NPT EptData{};
	return reinterpret_cast<u64>(gpa2hpa(GuestPhysical, &EptData));
}

bool read_guest_va_arr(u64 DirBase, u64 Address, pv Buffer, u32 Size)
{
	SIZE_T CurOffset = 0;
	SIZE_T TotalSize = Size;

	while (TotalSize)
	{
		auto host_phys = gva2hpa(DirBase, Address + CurOffset);
		if (!host_phys) {
			return false;
		}

		const u32 ReadSize = min(0x1000 - (host_phys & 0xFFF), TotalSize);
		if (!read_pa_arr(host_phys, reinterpret_cast<pv>(reinterpret_cast<u64>(Buffer) + CurOffset), ReadSize))
			return false;

		TotalSize -= ReadSize;
		CurOffset += ReadSize;
	}

	return true;
}

bool write_guest_va_arr(u64 DirBase, u64 Address, pv Buffer, u32 Size)
{
	SIZE_T CurOffset = 0;
	SIZE_T TotalSize = Size;

	while (TotalSize)
	{
		auto host_phys = gva2hpa(DirBase, Address + CurOffset);
		if (!host_phys) {
			return false;
		}

		const u32 ReadSize = min(0x1000 - (host_phys & 0xFFF), TotalSize);
		if (!write_pa_arr(host_phys, reinterpret_cast<pv>(reinterpret_cast<u64>(Buffer) + CurOffset), ReadSize))
			return false;

		TotalSize -= ReadSize;
		CurOffset += ReadSize;
	}

	return true;
}

bool memset_guest_va_arr(u64 DirBase, u64 Address, u8 Value, u32 Size)
{
	SIZE_T CurOffset = 0;
	SIZE_T TotalSize = Size;

	while (TotalSize)
	{
		auto host_phys = gva2hpa(DirBase, Address + CurOffset);
		if (!host_phys) {
			return false;
		}

		const u32 ReadSize = min(0x1000 - (host_phys & 0xFFF), TotalSize);
		if (!memset_pa_arr(host_phys, Value, ReadSize))
			return false;

		TotalSize -= ReadSize;
		CurOffset += ReadSize;
	}

	return true;
}

template <typename T, typename A>
inl T read_guest_va(u64 DirBase, A VirtAddress)
{
	T Data{};
	if (!read_guest_va_arr(DirBase, (u64)VirtAddress, &Data, sizeof(T))) {
		return T{};
	}

	return Data;
}

template <typename T, typename A>
inl bool write_guest_va(u64 DirBase, T VirtAddress, A Data)
{
	if (!write_guest_va_arr(DirBase, (u64)VirtAddress, &Data, sizeof(A))) {
		return false;
	}

	return true;
}

inline pv map_phys_page(u64 PhysAddress)
{
	return MappedHostPhys + PhysAddress;
}

template<class T = void>
inline T* TranslatePhys(u64 PhysAddress)
{
	return (T*)(MappedHostPhys + PhysAddress);
}

#endif


