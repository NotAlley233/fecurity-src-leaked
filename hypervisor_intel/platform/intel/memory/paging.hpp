#pragma once

#ifndef INTEL_PAGING_HPP
#define INTEL_PAGING_HPP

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

//#include <invpcidintrin.h>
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

#include "shared/debug.hpp"

inl u64 ShiftPhysical(u64 Pfn)
{
	return Pfn << PAGE_SHIFT;
}

//guest physical
noinl pv gpa2hpa(u64 PhyicalAddress, QUERY_EPT* PagingData = nullptr)
{
	const VIRTUAL_ADDRESS GuestPhysical{ .Value = PhyicalAddress };

	const EPT_POINTER EptPointer = GetEptPointer();
	const uint64_t Pml4ePfn = EptPointer.GetEptPml4ePhysicalPfn();

	const auto& PML4E = reinterpret_cast<EPT_PML4E*>(MappedHostPhys + ShiftPhysical(Pml4ePfn))[GuestPhysical.IndexPML4];

	if (!PML4E.ReadAccess && !PML4E.ExecuteAccess)
	{
		return nullptr;
	}

	const uint64_t PdptePfn = PML4E.GetEptPdptePhysicalPfn();

	const auto& Pdpte = reinterpret_cast<EPT_PDPTE*>(MappedHostPhys + ShiftPhysical(PdptePfn))[GuestPhysical.IndexPDPT];
	if (!Pdpte.page1gb.ReadAccess &&
		!Pdpte.page1gb.ExecuteAccess)
	{
		return nullptr;
	}

	if (PagingData)
	{
		PagingData->PEPDPTE = reinterpret_cast<ULONG64>(&Pdpte) - MappedHostPhysAsU64;
		PagingData->EPDPTE = Pdpte;
		PagingData->page_size = PAGE_1GB;
	}

	if (Pdpte.page1gb.LargePage)
	{
		return reinterpret_cast<pv>(((u64)Pdpte.page1gb.PagePhysicalPfn * PAGE_1GB) + GuestPhysical.Offset1GB);
	}

	const auto& EptPde = reinterpret_cast<EPT_PDE*>(MappedHostPhys + ShiftPhysical(Pdpte.page2mb.EptPdePhysicalPfn))[GuestPhysical.IndexPD];

	if (!EptPde.page2mb.ReadAccess &&
		!EptPde.page2mb.ExecuteAccess)
	{
		return nullptr;
	}


	if (PagingData)
	{
		PagingData->PEPDE = reinterpret_cast<ULONG64>(&EptPde) - MappedHostPhysAsU64;
		PagingData->EPDE = EptPde;
		PagingData->page_size = PAGE_2MB;
	}

	if (EptPde.page2mb.LargePage)
	{
		return reinterpret_cast<pv>(((u64)EptPde.page2mb.PagePhysicalPfn * PAGE_2MB) + GuestPhysical.Offset2MB);
	}

	const auto& EptPte = reinterpret_cast<EPT_PTE*>(MappedHostPhys + ShiftPhysical(EptPde.page4kb.EptPtePhysicalPfn))[GuestPhysical.IndexPT];

	if (!EptPte.ReadAccess &&
		!EptPte.ExecuteAccess) {
		return nullptr;
	}

	if (PagingData)
	{
		PagingData->PEPTE = reinterpret_cast<ULONG64>(&EptPte) - MappedHostPhysAsU64;
		PagingData->EPTE = EptPte;
		PagingData->page_size = PAGE_4KB;
	}

	return reinterpret_cast<pv>(((u64)EptPte.PageFrameNumber * PAGE_4KB) + GuestPhysical.Offset4KB);
}

//void teseee()
//{
//	constexpr u64 highphys = PAGE_1GB * 128;
//	for (u64 i = 0; i < highphys;)
//	{
//		QUERY_EPT Query;
//		if (gpa2hpa(i, &Query))
//		{
//			i += Query.page_size;
//		}
//		else
//		{
//			i += PAGE_4KB;
//		}
//	}
//}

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
		if(!read_pa_arr(HostPhys, reinterpret_cast<pv>(reinterpret_cast<u64>(Buffer) + CurOffset), ReadSize))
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

		if(!write_pa_arr(host_phys, reinterpret_cast<pv>(reinterpret_cast<u64>(Buffer) + CurOffset), ReadSize))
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

noinl u64 gva2gpa(u64 DirBase, u64 Address, QUERY_PTE* PagingData = nullptr)
{
	PTE CR3{ DirBase & ~0xf };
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
		return ((u64)pdpte.pfn << 12) + VirtualAddress.Offset1GB;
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
		return (((u64)pde.pfn << 12) + VirtualAddress.Offset2MB);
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
	return (((u64)pte.pfn << 12) + VirtualAddress.Offset4KB);
}

//noinl u64 gva2gpa(u64 DirBase, u64 Address, QUERY_PTE* PagingData = nullptr)
//{
//	PTE CR3{ .value = (DirBase & ~0xf) };
//	const VIRTUAL_ADDRESS VirtualAddress{ .Value = Address };
//
//	//query pml4e
//	auto& Pml4E = reinterpret_cast<PTE*>(MappedHostPhys + CR3.to_phys())[VirtualAddress.IndexPML4];
//	if (!Pml4E.present || !Pml4E.pfn)
//	{
//		return NULL;
//	}
//
//	//save pml4e
//	if (PagingData) {
//		PagingData->pPML4E = reinterpret_cast<u64>(&Pml4E) - MappedHostPhysAsU64;
//		PagingData->PML4E.value = Pml4E.value;
//	}
//
//	//query pdpte
//	auto& Pdpte = reinterpret_cast<PTE*>(MappedHostPhys + Pml4E.to_phys())[VirtualAddress.IndexPDPT];
//	if (!Pdpte.present || !Pdpte.pfn) {
//		return NULL;
//	}
//
//	//save pdpte
//	if (PagingData) {
//		PagingData->pPDPTE = reinterpret_cast<u64>(&Pdpte) - MappedHostPhysAsU64;
//		PagingData->PDPTE.value = Pdpte.value;
//	}
//
//	//is 1gb page
//	if (Pdpte.large_page)
//	{
//		return Pdpte.to_phys() + VirtualAddress.Offset1GB;
//	}
//
//	//query pde
//	auto& Pde = reinterpret_cast<PTE*>(MappedHostPhys + Pdpte.to_phys())[VirtualAddress.IndexPD];
//	if (!Pde.present || !Pde.pfn) {
//		return NULL;
//	}
//
//	//save pde
//	if (PagingData) {
//		PagingData->pPDE = reinterpret_cast<u64>(&Pde) - MappedHostPhysAsU64;
//		PagingData->PDE.value = Pde.value;
//	}
//
//	//is 2mb page
//	if (Pde.large_page) {
//		return Pdpte.to_phys() + VirtualAddress.Offset2MB;
//	}
//
//	//query pte
//	auto& Pte = reinterpret_cast<PTE*>(MappedHostPhys + Pde.to_phys())[VirtualAddress.IndexPT];
//	if (!Pte.present || !Pte.pfn) {
//		return NULL;
//	}
//
//	//save pte
//	if (PagingData) {
//		PagingData->pPTE = reinterpret_cast<u64>(&Pte) - MappedHostPhysAsU64;
//		PagingData->PTE.value = Pte.value;
//	}
//
//	//is 4kb page
//	return Pte.to_phys() + VirtualAddress.Offset4KB;
//}

u64 gva2hpa(const u64 cr3, const u64 va, QUERY_PTE* PagingData = nullptr, QUERY_EPT* EptData = nullptr)
{
	auto GuestPhysical = gva2gpa(cr3, va, PagingData);
	if (!GuestPhysical) {
		return 0;
	}
	return reinterpret_cast<u64>(gpa2hpa(GuestPhysical, EptData));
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
		if(!write_pa_arr(host_phys, static_cast<pb>(Buffer) + CurOffset, ReadSize))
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

#endif