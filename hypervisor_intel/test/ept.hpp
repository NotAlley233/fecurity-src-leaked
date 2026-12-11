#include "mtrr.hpp"

namespace EptPointerProxy
{
	constexpr size_t EptPdCount = 64;

	struct EptPointerTable_t
	{
		// EPT PML4
		alignas(0x1000) EPT_PML4E Pml4[512];

		// EPT PDPT - a single one covers 512GB of physical memory
		alignas(0x1000) EPT_PDPTE Pdpt[512];

		// an array of EPT PDs - each PD covers 1GB
		alignas(0x1000) EPT_PDE   Pd[EptPdCount][512];
	};

#pragma clang section bss=".pad"
    inline EptPointerTable_t EptPointerTable;
#pragma clang section bss=""

    inline u64 CompiledPointerCachedPageFrameNumber = 0;

    inline auto BuildPointer()
	{
		if (CompiledPointerCachedPageFrameNumber) {
			return CompiledPointerCachedPageFrameNumber;
		}

		Init();

		// setup the first PML4E so that it points to our PDPT
		auto& Pml4E = EptPointerTable.Pml4[0];
		Pml4E.Flags = 0;
		Pml4E.ReadAccess = 1;
		Pml4E.WriteAccess = 1;
		Pml4E.ExecuteAccess = 1;
		Pml4E.Accessed = 0;
		Pml4E.UserModeExecuteAccess = 1;
		Pml4E.SetEptPdptePhysicalPfn(MiGetPteAddress(&EptPointerTable.Pdpt[0])->pfn);

		// MTRR data for setting memory types
		auto const mtrrs = read_mtrr_data();

		// more accurate map LOW PHYS (static mtrr)
		for (size_t i = 0; i < EptPdCount; ++i)
		{
			// point each PDPTE to the corresponding PD
			auto& pdpte = EptPointerTable.Pdpt[i];
			pdpte.val = 0;
			pdpte.page2mb.ReadAccess = 1;
			pdpte.page2mb.WriteAccess = 1;
			pdpte.page2mb.ExecuteAccess = 1;
			pdpte.page2mb.Accessed = 0;
			pdpte.page2mb.UserModeExecuteAccess = 1;
			pdpte.page2mb.EptPdePhysicalPfn = MiGetPteAddress(&EptPointerTable.Pd[i])->pfn;

			for (size_t j = 0; j < 512; ++j)
			{
				// identity-map every GPA to the corresponding HPA
				auto& pde = EptPointerTable.Pd[i][j];
				pde.val = 0;
				pde.page2mb.ReadAccess = 1;
				pde.page2mb.WriteAccess = 1;
				pde.page2mb.ExecuteAccess = 1;
				pde.page2mb.IgnorePat = 0;
				pde.page2mb.LargePage = 1;
				pde.page2mb.Accessed = 0;
				pde.page2mb.Dirty = 0;
				pde.page2mb.UserModeExecuteAccess = 1;
				pde.page2mb.SuppressVe = 0;
				pde.page2mb.PagePhysicalPfn = (i << 9) + j;
				pde.page2mb.Type = calc_mtrr_mem_type(mtrrs,
					(u64)pde.page2mb.PagePhysicalPfn << 21, 0x1000 << 9);
			}
		}

		CompiledPointerCachedPageFrameNumber = MiGetPteAddress(&EptPointerTable.Pml4[0])->pfn;

		return CompiledPointerCachedPageFrameNumber;
	}

	noinl void OnUpdate(const EPT_POINTER* EptPointer)
	{
		EPT_POINTER NewPointer = *EptPointer;
		////
		//NewPointer.SetEptPml4ePhysicalPfn(BuildPointer());
		_vmx_vmwrite(VMCS_CTRL_EPT_POINTER, NewPointer.Flags);
	}
}

