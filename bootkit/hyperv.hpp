#pragma once

constexpr u64 hv_payload_base1 = 0x7FA00008A000;


#include <stl/align.hpp>

struct CPUVendor
{
	union
	{
		char _Str[16]{};
		unsigned int Vendor[3];
	} u;
	constexpr CPUVendor() = default;

	bool GenuineIntel() const
    {
		return u.Vendor[0] == 0x756e6547 && u.Vendor[1] == 0x49656e69 && u.Vendor[2] == 0x6c65746e;
	}

	bool AuthenticAMD() const
    {
		return u.Vendor[0] == 0x68747541 && u.Vendor[1] == 0x69746E65 && u.Vendor[2] == 0x444D4163;
	}
};

inline CPUVendor GetCPUVendor()
{
	CPUVendor Vendor = {};
	unsigned int _eax;
	__asm
	{
		xor eax, eax
		xor ecx, ecx
		cpuid
		mov _eax, eax
		lea r10, [Vendor]
		mov[r10], ebx
		mov[r10 + 4], edx
		mov[r10 + 8], ecx
	}
	return Vendor;
}

inline u64 hv_entry_point = 0;
inline u64 hv_payload_buffer = 0;
inline u64 hv_payload_buffer_size = 0;
inline u64 hyperv_va_sz = 0;
shithook hvloader_exec_hv;

pv hvloader_exec_hv_hk2(u64 hv_cr3, u64 hv_entry, u64 a3, u64 a4)
{
	hvloader_exec_hv.set_state(false);
	u64 cur_buff_ptr = hv_payload_buffer;

	//com debuff
	//com_init();

	//set fastphys pml4e
	PTE pml4e;
	pml4e.value = 0;
	pml4e.present = 1;
	pml4e.write = 1;
	pml4e.pfn = MiGetPteAddress(cur_buff_ptr)->pfn;
	const int pml4_off = (mapped_host_phys_pml * 8ull);
	const u64 hv_exe_dirbase = hv_cr3 & 0xFFFFFFFFFFFFF000ull;
	ReadWritePaPageSimple(hv_exe_dirbase + pml4_off, &pml4e.value, 8, 1);

	//build fastphys pdpt
	auto pdpt = (PTE*)cur_buff_ptr;
	cur_buff_ptr += PAGE_4KB;
	for (int i = 0; i < mapped_host_phys_gb; ++i) {
		auto& pdpte = pdpt[i];
		pdpte.value = 0;
		pdpte.present = 1;
		pdpte.write = 1;
		pdpte.pfn = MiGetPteAddress(cur_buff_ptr + (PAGE_4KB * i))->pfn;
	}

	//build fastphys pd
	for (int a = 0; a < mapped_host_phys_gb; ++a) {
		const auto base_pfn = PAGE_1GB_PFN * a;
		auto pd = (PTE*)(cur_buff_ptr + (PAGE_4KB * a));
		for (int b = 0; b < PXE_PER_PAGE; ++b) {
			auto& pde = pd[b];
			pde.value = 0;
			pde.present = 1;
			pde.write = 1;
			pde.large_page = 1; //2mb page
			pde.pfn = base_pfn + (b * PXE_PER_PAGE);
		}
	}

	//skip alloc pages
	cur_buff_ptr += mapped_host_phys_gb * PAGE_4KB;
	cur_buff_ptr += PAGE_4KB;

	//com_printf("hv base: %p, hv entry off: %p", hv_entry - hv_entry_off, hv_entry_off);
	//com_printf("membase: %p", hv_payload_buffer);

	/* set payload pdpt */ {
		auto& pdpte = pdpt[mapped_host_phys_gb];
		pdpte.value = 0;
		pdpte.present = 1;
		pdpte.write = 1;
		pdpte.pfn = MiGetPteAddress(cur_buff_ptr)->pfn;
	}

	//calc payload size
	const int num_4kb_pages_buff = hv_payload_buffer_size / PAGE_4KB;
	const int num_2mb_pages_buff = falign(hv_payload_buffer_size, PAGE_2MB) / PAGE_2MB;

	/* set payload pd*/ {
		auto pd = (PTE*)cur_buff_ptr;
		for (int i = 0; i < num_2mb_pages_buff; ++i) {
			auto& pde = pd[i];
			pde.value = 0;
			pde.present = 1;
			pde.write = 1;
			const int page_off = PAGE_4KB + (i * PAGE_4KB);
			pde.pfn = MiGetPteAddress(cur_buff_ptr + page_off)->pfn;
		}
	}

	//skip alloc pages
	cur_buff_ptr += PAGE_4KB;

	/* set payload pt*/ {
		for (int a = 0; a < num_2mb_pages_buff; ++a) {
			auto pt = (PTE*)(cur_buff_ptr + (PAGE_4KB * a));
			for (int b = 0; b < num_4kb_pages_buff; ++b) {
				int pte_indx = b % 512;
				auto& pte = pt[pte_indx];
				pte.value = 0;
				pte.present = 1;
				pte.write = 1;
				const int page_off = ((a * PXE_PER_PAGE) + pte_indx) * PAGE_4KB;
				pte.pfn = MiGetPteAddress(hv_payload_buffer + page_off)->pfn;
			}
		}
	}

	//skip alloc pages
	cur_buff_ptr += num_2mb_pages_buff * PAGE_4KB;

	//com_printf("mem off: %p", cur_buff_off);

	/* inject hv payload */
	{
		auto Vendor = GetCPUVendor();

		//decrypt hv playload
		const auto hv_paste_ptr =
			Vendor.GenuineIntel() ? &hypevisor_intel_raw_bytes[0] :
			Vendor.AuthenticAMD() ? &hypevisor_amd_raw_bytes[0] : nullptr;

		//parse pe
		pe_file hv_paste_pe(hv_paste_ptr, false);
		const auto mapper_ctx_off = hv_paste_pe.get_export_ptr(1);

		//calc payload base
	    auto hv_payload_base = (pb)cur_buff_ptr;
		const u64 buff_delta = cur_buff_ptr - hv_payload_buffer;
		const u64 hv_payload_base_va = 0x7FA000000000ull + buff_delta;
		const u32 hv_payload_va_sz = map_image(
			hv_paste_ptr, &hv_paste_pe, hv_payload_base,
			hypevisor_id, reinterpret_cast<pb>(hv_payload_base_va));

		//fixup payload map ctx
		mapper_ctx_hv.VCpuRequest = reinterpret_cast<decltype(mapper_ctx_hv.VCpuRequest)>(reinterpret_cast<u64>(mapper_ctx_hv.VCpuRequest) + (hv_entry - hv_entry_point));
		mapper_ctx_hv.OriginalHandler.Handler += (hv_entry - hv_entry_point);
		mapper_ctx_hv.Handler2.Handler += (hv_entry - hv_entry_point);

		const u64 hyperv_base = (u64)(hv_entry - hv_entry_point);
		mapper_ctx_hv.hv_base_mod = { hyperv_base, hyperv_va_sz };
		mapper_ctx_hv.hv_payload_mod_def_base = hv_paste_pe.nt_hdr64->OptionalHeader.ImageBase;
		mapper_ctx_hv.hv_payload_mod = { hv_payload_base_va, hv_payload_va_sz };

		//write payload map ctx
		const auto mapper_ctx_ptr = hv_payload_base + mapper_ctx_off;
		__memcpy(mapper_ctx_ptr, &mapper_ctx_hv, sizeof(mapper_ctx_hv));
	}

	return hvloader_exec_hv.hook_addr;
}

//pv hvloader_exec_hv_hk2(u64 hv_cr3, u64 hv_entry, u64 a3, u64 a4)
//{
//	hvloader_exec_hv.set_state(false);
//
//	//com debuff
//	com_init();
//
//	//build fastphys pml4
//	PTE pml4e{};
//	pml4e.present = 1;
//	pml4e.write = 1;
//	pml4e.pfn = MiGetPteAddress(hv_payload_buffer)->pfn;
//	ReadWritePaPageSimple((hv_cr3 & 0xFFFFFFFFFFFFF000ull) + (255ull * 8ull), &pml4e.value, 8, 1);
//
//	//build fastphys pdpt
//	auto pdpt = (PTE*)hv_payload_buffer;
//	for (int i = 0; i < mapped_host_phys_gb; ++i) {
//		auto& pdpte = pdpt[i];
//		pdpte.value = 0;
//		pdpte.present = 1;
//		pdpte.write = 1;
//		pdpte.large_page = 1; //1gb page
//		pdpte.pfn = PAGE_1GB_PFN * i;
//		pdpte.page_cache_disable = 1;
//	}
//
//	//com_printf("hv base: %p, hv entry off: %p", hv_entry - mapper_ctx_hv.hv_entry_off, mapper_ctx_hv.hv_entry_off);
//	com_printf("membase: %p", hv_payload_buffer);
//
//	/* set payload pdpt */ {
//		auto& pdpte = pdpt[128];
//		pdpte.value = 0;
//		pdpte.present = 1;
//		pdpte.write = 1;
//		pdpte.pfn = MiGetPteAddress(hv_payload_buffer + 0x1000)->pfn;
//	}
//
//	/* set payload pd*/ {
//		auto pd = (PTE*)(hv_payload_buffer + 0x1000);
//		for (int i = 0; i < 8; ++i) {
//			auto& pde = pd[i];
//			pde.value = 0;
//			pde.present = 1;
//			pde.write = 1;
//			pde.pfn = MiGetPteAddress(hv_payload_buffer + 0x2000 + (i * 0x1000))->pfn;
//		}
//	}
//
//	/* set payload pt*/ {
//		for (int a = 0; a < 8; ++a) {
//			auto pt = (PTE*)(hv_payload_buffer + 0x2000 + (0x1000 * a));
//			for (int b = 0; b < 512; ++b) {
//				auto& pte = pt[b];
//				pte.value = 0;
//				pte.present = 1;
//				pte.write = 1;
//				pte.pfn = MiGetPteAddress(hv_payload_buffer + (((a * 512) + b) * 0x1000))->pfn;
//				//pte.pfn = bullshit_16mb_pfn[(a * 512) + b];
//			}
//		}
//	}
//
//	/* inject hv payload */
//	{
//		auto Vendor = GetCPUVendor();
//
//		//decrypt hv playload
//		const auto hv_paste_ptr =
//			Vendor.GenuineIntel() ? &hypevisor_intel_raw_bytes[0] :
//			Vendor.AuthenticAMD() ? &hypevisor_amd_raw_bytes[0] : nullptr;
//
//		//calc payload base
//		const auto hv_payload_base = (pb)hv_payload_buffer + 0xA000;
//
//		//rebase image
//		pe_file hv_paste_pe(hv_paste_ptr, false);
//		RelocateImage(hv_paste_pe.nt_hdr64, 0x7FA00000A000, hv_paste_ptr);
//
//		//copy sects
//		for (int i = 0; i < hv_paste_pe.sect_cnt; ++i)
//		{
//			auto sect = hv_paste_pe.get_sect(i).second;
//
//			const auto va_size = sect.va_size;
//			const auto va_addr = hv_payload_base + sect.va;
//
//			//wipe & write data
//			__memzero(va_addr, va_size);
//			if (auto raw_sz = sect.raw_size) {
//				__memcpy(va_addr, sect.raw_ptr, raw_sz);
//			}
//		}
//
//		//fixup payload map ctx
//		mapper_ctx_hv.VCpuRequest = reinterpret_cast<decltype(mapper_ctx_hv.VCpuRequest)>(reinterpret_cast<u64>(mapper_ctx_hv.VCpuRequest) + (hv_entry - hv_entry_point));
//		mapper_ctx_hv.OriginalHandler.Handler += (hv_entry - hv_entry_point);
//
//		//write payload map ctx
//		const auto mapper_ctx_off = hv_paste_pe.get_export_ptr(1);
//		const auto mapper_ctx_ptr = hv_payload_base + mapper_ctx_off;
//		__memcpy(mapper_ctx_ptr, &mapper_ctx_hv, sizeof(mapper_ctx_hv));
//	}
//
//	//com_printf("hook_addr: %p", hvloader_exec_hv.hook_addr);
//
//	return hvloader_exec_hv.hook_addr;
//}


//pv hvloader_exec_hv_hk2(u64 hv_cr3, u64 hv_entry, u64 a3, u64 a4)
//{
//	hvloader_exec_hv.set_state(false);
//	constexpr int num_2mb_pages_map = 8;
//	u64 cur_buff_ptr = hv_payload_buffer;
//
//	//com debuff
//	com_init();
//
//	//set fastphys pml4e
//	PTE pml4e;
//	pml4e.value = 0;
//	pml4e.present = 1;
//	pml4e.write = 1;
//	pml4e.pfn = MiGetPteAddress(cur_buff_ptr)->pfn;
//	ReadWritePaPageSimple((hv_cr3 & 0xFFFFFFFFFFFFF000ull) +
//		(mapped_host_phys_pml * 8ull), &pml4e.value, 8, 1);
//
//	//build fastphys pdpt
//	auto pdpt = (PTE*)cur_buff_ptr;
//	cur_buff_ptr += PAGE_4KB;
//	for (int i = 0; i < mapped_host_phys_gb; ++i) {
//		auto& pdpte = pdpt[i];
//		pdpte.value = 0;
//		pdpte.present = 1;
//		pdpte.write = 1;
//
//		//link pdpte to pd pfn
//		pdpte.pfn = MiGetPteAddress(cur_buff_ptr + (PAGE_4KB * i))->pfn;
//	}
//
//	//build fastphys pd
//	for (int a = 0; a < mapped_host_phys_gb; ++a) {
//		const auto base_pfn = PAGE_1GB_PFN * a;
//		auto pd = (PTE*)(cur_buff_ptr + (PAGE_4KB * a));
//		for (int b = 0; b < PXE_PER_PAGE; ++b) {
//			auto& pde = pd[b];
//			pde.value = 0;
//			pde.present = 1;
//			pde.write = 1;
//			pde.large_page = 1; //2mb page
//			pde.pfn = base_pfn + (b * PXE_PER_PAGE); //link to 2mb page
//		}
//	}
//
//	//skip alloc pages
//	cur_buff_ptr += mapped_host_phys_gb * PAGE_4KB;
//	cur_buff_ptr += PAGE_4KB;
//
//	//com_printf("hv base: %p, hv entry off: %p", hv_entry - hv_entry_off, hv_entry_off);
//	//com_printf("membase: %p", hv_payload_buffer);
//
//	/* set payload pdpt */ {
//		auto& pdpte = pdpt[mapped_host_phys_gb];
//		pdpte.value = 0;
//		pdpte.present = 1;
//		pdpte.write = 1;
//		pdpte.pfn = MiGetPteAddress(cur_buff_ptr)->pfn;
//	}
//
//	/* set payload pd*/ {
//		auto pd = (PTE*)cur_buff_ptr;
//		for (int i = 0; i < num_2mb_pages_map; ++i) {
//			auto& pde = pd[i];
//			pde.value = 0;
//			pde.present = 1;
//			pde.write = 1;
//			pde.pfn = MiGetPteAddress(cur_buff_ptr +
//				PAGE_4KB + (i * PAGE_4KB))->pfn;
//		}
//	}
//
//	//skip alloc pages
//	cur_buff_ptr += PAGE_4KB;
//
//	/* set payload pt*/ {
//		for (int a = 0; a < num_2mb_pages_map; ++a) {
//			auto pt = (PTE*)(cur_buff_ptr + (PAGE_4KB * a));
//			for (int b = 0; b < PXE_PER_PAGE; ++b) {
//				auto& pte = pt[b];
//				pte.value = 0;
//				pte.present = 1;
//				pte.write = 1;
//				pte.pfn = MiGetPteAddress(hv_payload_buffer + (((a * PXE_PER_PAGE) + b) * PAGE_4KB))->pfn;
//			}
//		}
//	}
//
//	//skip alloc pages
//	cur_buff_ptr += num_2mb_pages_map * PAGE_4KB;
//
//	//com_printf("mem off: %p", cur_buff_off);
//
//	/* inject hv payload */
//	{
//		//decrypt hv playload
//		auto Vendor = GetCPUVendor();
//
//		//decrypt hv playload
//		const auto hv_paste_ptr =
//			Vendor.GenuineIntel() ? &hypevisor_intel_raw_bytes[0] :
//			Vendor.AuthenticAMD() ? &hypevisor_amd_raw_bytes[0] : nullptr;
//
//		//parse pe
//		pe_file hv_paste_pe(hv_paste_ptr, false);
//		const auto mapper_ctx_off = hv_paste_pe.get_export_ptr(1);
//
//		//calc payload base
//		const auto hv_payload_base = (pb)cur_buff_ptr;
//
//		//rebase image
//		const u64 buff_delta = cur_buff_ptr - hv_payload_buffer;
//		RelocateImage(hv_paste_pe.nt_hdr64, 0x7FA000000000ull + buff_delta, hv_paste_ptr);
//
//		//copy sects
//		for (int i = 0; i < hv_paste_pe.sect_cnt; ++i)
//		{
//			//parse sect
//			auto sect = hv_paste_pe.get_sect(i).second;
//			const auto va_size = sect.va_size;
//			const auto va_addr = hv_payload_base + sect.va;
//
//			//wipe & write data
//			__memzero(va_addr, va_size);
//			if (auto raw_sz = sect.raw_size) {
//				__memcpy(va_addr, sect.raw_ptr, raw_sz);
//			}
//		}
//
//		//fixup payload map ctx
//		mapper_ctx_hv.VCpuRequest = reinterpret_cast<decltype(mapper_ctx_hv.VCpuRequest)>(reinterpret_cast<u64>(mapper_ctx_hv.VCpuRequest) + (hv_entry - hv_entry_point));
//		mapper_ctx_hv.OriginalHandler.Handler += (hv_entry - hv_entry_point);
//
//		//write payload map ctx
//		const auto mapper_ctx_ptr = hv_payload_base + mapper_ctx_off;
//		__memcpy(mapper_ctx_ptr, &mapper_ctx_hv, sizeof(mapper_ctx_hv));
//	}
//
//	return hvloader_exec_hv.hook_addr;
//}
//
naked void hvloader_exec_hv_hk(u64 hv_cr3, u64 a2, u64 a3, u64 a4)
{
	__asm {
		push rcx
		push rdx
		push r8
		push r9
		sub rsp, 0x28

		call hvloader_exec_hv_hk2

		add rsp, 0x28
		pop r9
		pop r8
		pop rdx
		pop rcx

		jmp rax
	}
}