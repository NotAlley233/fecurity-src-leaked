#define __INTRIN_H
#define INCLUDE_APPLICATION_RESOURCES
#include "globals.hpp"
#include <utils/shared/assembler.hpp>
#include "utils/uefi/efi_sdk.hpp"
#include "utils/inline_hook.hpp"

#include "../headers/shared_data_hv.hpp"
#include "../headers/shared_data.hpp"
#include "../headers/application_resources.hpp"

#include "utils/boot_part.hpp"

#include <utils/kernel/port_debug.hpp>


//#include "spoofer/spoofer_efi.hpp"

u64 ntos_base = 0;

#include "utils/helpers.hpp"
#include "utils/mapper.hpp"

#ifndef HOOK_DETOUR_SIMPLE_DETOUR_MEMCPY
#define HOOK_DETOUR_SIMPLE_DETOUR_MEMCPY _movsb
#endif

#include <hook/detour/simple.hpp>

shithook get_image_size_detour;
shithook winload_loadimg_detour;

u64 get_image_size_hk(u64 a1, u64 a2, u64 a3, u64 a4, u64 a5, u64 a6)
{
	get_image_size_detour.set_state(false);
    const auto ret = get_image_size_detour.call_org(a1, a2, a3, a4, a5, a6);
	get_image_size_detour.set_state(true);
	auto& image_sz = *(u32*)a3;
	if (image_sz > 10485760/*10Mb*/) {
		image_sz += 20971520/*10Mb*/;//20971520
	}
	return ret;
}

#include "structures.hpp"

#include "../headers/sdk/hypevisor_sdk.hpp"

#include "hwid/hwid.hpp"

#include <stl/fixed_queue.hpp>

#include "hyperv.hpp"

#define EPT_SDK_WITHOUT_USERMODE
#include <ept/eptsdk.hpp>

u64 BgDisplayStringFn;

map_ctx_t* postmap_ctx;

char(*BlUtlCheckSum)(int Key, pb Buffer, u32 BufferSize, int Flags) = nullptr;
EFI_STATUS(*BlMmMapPhysicalAddressEx)(pb* VirtualAddress, pb PhysicalAddress, SIZE_T Size, int, int) = nullptr;
EFI_STATUS(*BlMmUnmapVirtualAddressEx)(pb VirtualAddress, SIZE_T Size, int) = nullptr;
EFI_STATUS(*BlUtlGetAcpiTable)(pb*, u32) = nullptr;
EFI_STATUS(*BlMmAllocatePagesInRange)(pb* Buffer, u64 PagesCount, u64 Flags, u64 AllocateFlags, u64, u64, u64) = nullptr;
EFI_STATUS(*BlMmAllocatePhysicalPagesInRange)(pb* PhysicalBuffer, u64 PagesCount, u64 Flags, u64 AllocateFlags, u64, u64, u64) = nullptr;
EFI_STATUS(*BlMmFreePhysicalPages)(pb PhysicalBuffer) = nullptr;

alignas(PAGE_4KB) u8 SmBiosTableCopy[8 * PAGE_4KB] = {};
pb SmBiosTableAllocatedMapped = nullptr;
pb SmBiosTableAllocatedPhysical = nullptr;

int PreparedPagesCount;
ULONG64 PreparedTableAddress;

int PrepareTableHeader(const SMBIOS3_TABLE_HEADER& HeaderCopy)
{
	int StructureTableAddressSwapped = 0;
	auto TableAddress = HeaderCopy.StructureTableAddress;
	const auto StartPageOffset = TableAddress & 0xFFF;
	TableAddress -= StartPageOffset;
	auto StructureTableMaximumSize = static_cast<int>(HeaderCopy.StructureTableMaximumSize + StartPageOffset);
	while (StructureTableMaximumSize > 0 && StructureTableAddressSwapped < 20)
	{
		memcpy(
			&SmBiosTableAllocatedMapped[PAGE_4KB * StructureTableAddressSwapped],
			reinterpret_cast<void*>(TableAddress),
			min(StructureTableMaximumSize, PAGE_4KB));
		TableAddress += PAGE_4KB;
		StructureTableMaximumSize -= PAGE_4KB;
		StructureTableAddressSwapped++;
	}
	return StructureTableAddressSwapped;
}


#include "spoofer.hpp"

#define AVOID_PAD4

shithook OslpInitializeFeatureSettingsDetour;
uint32_t FeatureSettingsOffset = 0;
void OslpInitializeFeatureSettings(void* a1, void* a2, _LOADER_PARAMETER_BLOCK* LoaderBlock)
{
	OslpInitializeFeatureSettingsDetour.set_state(false);
	OslpInitializeFeatureSettingsDetour.call_org(a1, a2, LoaderBlock);
	OslpInitializeFeatureSettingsDetour.set_state(true);

	LoaderBlock->Extension->KernelCetEnabled = false;

	*reinterpret_cast<uint32_t*>(reinterpret_cast<pb>(LoaderBlock->Extension) + FeatureSettingsOffset) |= (1 << 1);
}

//shithook GetVariableDetour;

inl void(*SystemStartupCallBack)(u64, PVIRTUAL_EFI_RUNTIME_SERVICES) = nullptr;

typedef struct _CONFIGURATION_COMPONENT
{
	INT Class;																//0x0
	CONFIGURATION_TYPE Type;                                                //0x4
	DEVICE_FLAGS Flags;                                                     //0x8
	USHORT Version;                                                         //0xc
	USHORT Revision;                                                        //0xe
	ULONG Key;                                                              //0x10
	union
	{
		ULONG AffinityMask;                                                 //0x14
		struct
		{
			USHORT Group;                                                   //0x14
			USHORT GroupIndex;                                              //0x16
		};
	};
	ULONG ConfigurationDataLength;                                          //0x18
	ULONG IdentifierLength;                                                 //0x1c
	CHAR* Identifier;                                                       //0x20
} CONFIGURATION_COMPONENT;

typedef struct _CONFIGURATION_COMPONENT_DATA
{
	_CONFIGURATION_COMPONENT_DATA* Parent;                          //0x0
	_CONFIGURATION_COMPONENT_DATA* Child;                           //0x8
	_CONFIGURATION_COMPONENT_DATA* Sibling;                         //0x10
	CONFIGURATION_COMPONENT ComponentEntry;                         //0x18
	void* ConfigurationData;                                        //0x40
} CONFIGURATION_COMPONENT_DATA, *PCONFIGURATION_COMPONENT_DATA;

FORCEINLINE void SpoofConfigurationComponents(PCONFIGURATION_COMPONENT_DATA Tree)
{
	using namespace Efi;
	while (Tree)
	{
		if (Tree->ComponentEntry.Type == DiskPeripheral &&
			Tree->ComponentEntry.IdentifierLength > 10)
		{
			RandomSeedReset SeedState(&LocalRandomComponent);
			FillStringRandomCharsHex(Tree->ComponentEntry.Identifier, Tree->ComponentEntry.IdentifierLength - 10);
		}
		if (Tree->Child)
			SpoofConfigurationComponents(Tree->Child);
		Tree = Tree->Sibling;
	}
}



shithook KiSystemStartupDetour;
noinl void OnSystemStartup(const PLOADER_PARAMETER_BLOCK LoaderBlock)
{
	com_init();

	if (!HyperVisorConnect(
		postmap_ctx->LogicalProcessorCount,
		hv_payload_buffer,
		postmap_ctx->hv_allow_range.first, 
		postmap_ctx->hv_allow_range.second))
	{
		com_printf("HyperVisorConnect Error");

		__debugbreak();

		return;
	}
    //com_printf("HyperVisorConnect Connected");

    KiSystemStartupDetour.set_state(false, &HyperVisorCmdWriteVirtual);
	winload_loadimg_detour.set_state(false, &HyperVisorCmdWriteVirtual);
	get_image_size_detour.set_state(false, &HyperVisorCmdWriteVirtual);
	BlUtlCopySmBiosTableDetour.set_state(false, &HyperVisorCmdWriteVirtual);
	OslpInitializeFeatureSettingsDetour.set_state(false, &HyperVisorCmdWriteVirtual);
	//GetVariableDetour.set_state(false, &HyperVisorCmdWriteVirtual);

	//LoaderBlock->Extension->KernelCetEnabled = false;

	//*reinterpret_cast<uint32_t*>(reinterpret_cast<pb>(LoaderBlock->Extension) + 0xDA4) |= 2;


	if (postmap_ctx->RunWithSpoofer)
	{
		SpoofSmBios(LoaderBlock);
		LoaderBlock->Extension->BootIdentifier =
			Efi::FillRandomGuid(LoaderBlock->Extension->BootIdentifier, Efi::LocalRandomSeed);
		SpoofConfigurationComponents(LoaderBlock->ConfigurationRoot);
	}

//#ifdef AVOID_PAD4
//	com_printf("%p-%p", postmap_ctx->hv_allow_range.first, postmap_ctx->hv_allow_range.second);
//	auto BaseAllowedRange = reinterpret_cast<pb>(postmap_ctx->hv_allow_range.first);
//	for (const auto BaseAllowedRangeEnd = reinterpret_cast<pb>(postmap_ctx->hv_allow_range.second); BaseAllowedRange < BaseAllowedRangeEnd; BaseAllowedRange += PAGE_4KB)
//	{
//		const auto Pde = MiGetPdeAddress(BaseAllowedRange);
//		Pde->no_execute = 0;
//		Pde->write = 1;
//		HyperVisorMakeExecutable(BaseAllowedRange);
//	}
//#endif

	if (SystemStartupCallBack)
	{
		//com_printf("SystemStartupCallBack");

		SystemStartupCallBack(
			ntos_base, 
			LoaderBlock->FirmwareInformation.u.EfiInformation.VirtualEfiRuntimeServices);
	}

	//com_printf("Startup Done");
}

u64 KiSystemStartup(u64 a1, u64 a2)
{
	OnSystemStartup(reinterpret_cast<_LOADER_PARAMETER_BLOCK*>(a1));

	return KiSystemStartupDetour.call_org(a1, a2);
}

#include <stl/cast.hpp>

void OnLoadNtoskrnl()
{
	com_init();
	

	pe_file ntos_pe(ntos_base, true);
    //const auto ntos_headers = ntos_pe.nt_hdr64;
	
	//init ntos vars
	//auto pad4_init_sect = ntos_pe.find_sect_by_name(E("Pad4")).second;
	auto ntos_init_sect = ntos_pe.find_sect_by_name(E("INIT")).second;
	auto ntos_text_sect = ntos_pe.find_sect_by_name(E(".text")).second;
	auto ntos_page_sect = ntos_pe.find_sect_by_name(E("PAGE")).second;

	const auto ntos_page_range = module_range_t(reinterpret_cast<pb>(ntos_base + ntos_page_sect.va), ntos_page_sect.va_size);
    //const auto ntos_range = module_range_t((pb)ntos_base, ntos_headers->OptionalHeader.SizeOfImage);
    const auto ntos_init_range = module_range_t((pb)ntos_base + ntos_init_sect.va, ntos_init_sect.va_size);


#ifdef AVOID_PAD4
	//auto ntos_pad4_range = module_range_t((pb)ntos_base + ntos_headers->OptionalHeader.SizeOfImage + PAGE_2MB, pad4_init_sect.va_size);
	//auto mapper_range = module_range_t(ntos_range.first + ntos_range.second + PAGE_2MB * 2 + PAGE_4KB * ShiftRightPagesNum, PAGE_2MB * 2);
#else
	auto mapper_range = module_range_t((pb)ntos_base + pad4_init_sect.va, pad4_init_sect.va_size);
#endif
    const auto ntos_text_range = module_range_t((pb)ntos_base + ntos_text_sect.va, ntos_text_sect.va_size);

#ifndef AVOID_PAD4
	//remove free pad4 sect
    const auto free_pad = FindPatternConstexprR2(ntos_init_range, "48 03 D1 E8 ? ? ? ? ? 8B ? E8 ? ? ? ? 85 C0");
	_stosb(free_pad + 3, 0x90, 5);

	//set pad4 sect execute
    auto exec_pad = FindPatternConstexprR2(ntos_init_range, "E8 ? ? ? ? F0 FF 0D ? ? ? ? 48 8B CE");
	_stosb(exec_pad, 0x90, 5);
#endif

    /*auto halIsPad = FindPatternConstexprR2(ntos_text_range, "F7 41 24 00 00 00 02 75 04 33 C0 C3");
	if (!halIsPad) {
		return;
	}
	u8 Catch[] = { 0x31, 0xC0, 0xC3 };
	_movsb(halIsPad, Catch, 3);*/

	

	//find hook exec postcall place
	auto hook_call = FindPatternConstexprR2(ntos_init_range, "E8 ? ? ? ? 33 C9 E8 ? ? ? ? BB ? ? ? ? 48 89");
	/*if (!hook_call) {
		return;
	}*/

	auto kdTrapRegisters = FindPatternConstexprR2(
		ntos_text_range,
		"44 88 ? 24 28 44 88 ? 24 20 4C 8B ? ? 8B ? 48 8B 55");

	/*if (!kdTrapRegisters)
		return;*/

	while (kdTrapRegisters[0] != 0xE8 || kdTrapRegisters[5] != 0x84 || kdTrapRegisters[6] != 0xC0)
		kdTrapRegisters--;

	if(mapper_ctx.LaunchInVGKMode || mapper_ctx.ForceCustomBuildNumber)
	{
		bool SpoofBuildNumber = false;
		auto NtBuildNumber = FindPatternConstexprR2(ntos_init_range, "C7 81 ? ? ? ? ? ? ? ? C7 41") + 0x6; // 22H2
		if (NtBuildNumber == reinterpret_cast<u8*>(0x6))
		{
			NtBuildNumber = FindPatternConstexprR2(ntos_init_range, "1B C0 05 ? ? ? ? A3") + 0x3; // 1909
			if (NtBuildNumber == reinterpret_cast<u8*>(0x3))
				NtBuildNumber = FindPatternConstexprR2(ntos_init_range, "B8 ? ? ? ? A3 ? ? ? ? ? ? ? ? 0F B7 05") + 0x1; // 21H2 - 1809
		}

		if (NtBuildNumber != reinterpret_cast<u8*>(0x1))
		{
			auto& BuildNumber = *reinterpret_cast<USHORT*>(NtBuildNumber);
			BuildNumber = mapper_ctx.ForceCustomBuildNumber ? static_cast<USHORT>(mapper_ctx.CustomBuildNumber) : 17134;
			SpoofBuildNumber = true;
		}

		if (SpoofBuildNumber)
		{
			auto CmpEditionVersion = FindPatternConstexprR2(ntos_page_range, "48 83 3D ? ? ? ? ? 74 ? 33 FF") + 0x8;
			if (CmpEditionVersion == reinterpret_cast<u8*>(0x8))
			{
				CmpEditionVersion = FindPatternConstexprR2(ntos_page_range, "66 39 07 75 1C") + 0x3;
				if (CmpEditionVersion != reinterpret_cast<u8*>(0x3))
					*CmpEditionVersion = 0x74;
			}
			else
				*CmpEditionVersion = 0x75;
		}
	}

	KiSystemStartupDetour.install_hook(
		ntos_base + pe_file(ntos_base, true).nt_hdr64->OptionalHeader.AddressOfEntryPoint,
		KiSystemStartup);

	//mapper_ctx.VmHost = reinterpret_cast<pv>(
	//	RVA(
	//		FindPatternConstexprR2(
	//			ntos_init_range, 
	//			"C7 40 C8 08 00 ? 00 0F 57 C0 F3 0F ? ? ? 48 8D 05"),
	//		22));

	//com_printf("VmHost %p", mapper_ctx.VmHost);

	//map main module
    const auto main_drv_mod_ptr = cheat_raw_bytes;
	FMemEnc(main_drv_mod_ptr, cheat_raw_bytes_sz, main_drv_mod_ptr);
	pe_file main_pe(main_drv_mod_ptr, false);

	//map postcall module
    const auto post_call_mod_ptr = (pb)postcall_raw_bytes;
	FMemEnc(post_call_mod_ptr, postcall_raw_bytes_sz, post_call_mod_ptr);
	pe_file postcall_pe(post_call_mod_ptr, false);


#ifdef AVOID_PAD4
	size_t ShiftRightPagesNum = *Conv<uint32_t*>(&mapper_ctx.serial[0]) % 1024;//512

	pb PageBuffer = nullptr;
	u64 BufferSize = ((
		main_pe.nt_hdr64->OptionalHeader.SizeOfImage + 
		postcall_pe.nt_hdr64->OptionalHeader.SizeOfImage + 0x10000/*reserved*/) / PAGE_4KB) + ShiftRightPagesNum;
	auto Status = BlMmAllocatePagesInRange(&PageBuffer, BufferSize, 0xE0000012, 0x424000, 0, 0, 0);//0x120000

	BufferSize <<= 12;

	//com_printf("%p %p %p", PageBuffer, BufferSize, Status);

	Stl::Random RandomMapper(*Conv<uint32_t*>(&mapper_ctx.serial[4]));

	auto ShiftValue = ShiftRightPagesNum << 12;
	for (auto
		* It = reinterpret_cast<uint64_t*>(PageBuffer),
		*End = reinterpret_cast<uint64_t*>(PageBuffer + BufferSize); It < End; It++)
	{
		*It = __rdtsc() * RandomMapper.NextUInt32();
	}
	auto mapper_range = module_range_t(PageBuffer + ShiftValue, BufferSize - ShiftValue);
#endif



	//map main module
	pb mainmod_base = mapper_range.first;
    const auto main_pe_va_sz = map_image(main_drv_mod_ptr, &main_pe, mainmod_base, chead_main_id);
	if (!main_pe_va_sz) {
		com_printf("failed to map main module");
		return;
	}

	//com_printf("MainModule Mapped");

	//set main ep
	mapper_ctx.drv_ep_va = reinterpret_cast<u64>(mainmod_base + main_pe.get_entry_point());

	//map postcall drv
	auto postcall_base = mapper_range.first + main_pe_va_sz;
    const auto postcall_img_sz = map_image(post_call_mod_ptr, &postcall_pe, postcall_base, postcall_id);
	if (!postcall_img_sz) {
		return;
	}

	//set hv allow range
	mapper_ctx.hv_allow_range = std::pair(
		(u64)mapper_range.first, 
		(u64)postcall_base + postcall_img_sz
	);

	//copy & set postcall mapctx
    postmap_ctx = reinterpret_cast<map_ctx_t*>(postcall_base + postcall_pe.get_export_ptr(1));
    const auto postmap_ctx_hv = reinterpret_cast<map_ctx_hv_t*>(postcall_base + postcall_pe.get_export_ptr(2));
    __memcpy(postmap_ctx_hv, &mapper_ctx_hv, sizeof(map_ctx_hv_t));
	__memcpy(postmap_ctx, &mapper_ctx, sizeof(map_ctx_t));
	postmap_ctx->BootGuid._64[1]--;




	//set mainmod mapctx
	auto& mainmod_ctx = *reinterpret_cast<map_ctx_t**>(mainmod_base + main_pe.get_export_ptr(1));
	mainmod_ctx = postmap_ctx;
	mainmod_ctx->TerminateProcessAddress = 0;

	{
		postmap_ctx->InitSkuSessionParameters = reinterpret_cast<void(*)()>(RVA(hook_call, 5));
		postmap_ctx->QueryPerfCounterFn = reinterpret_cast<void*>(RVA(hook_call, 12));
		hook_call[0] = 0x48;
		hook_call[1] = 0xB8;
		*reinterpret_cast<uint64_t*>(hook_call + 2) = reinterpret_cast<u64>(postcall_base + postcall_pe.get_entry_point());
		hook_call[10] = 0xFF;
		hook_call[11] = 0xD0;
	}

	if(const auto Callback = main_pe.get_export_ptr(5))
	    SystemStartupCallBack = reinterpret_cast<decltype(SystemStartupCallBack)>(mainmod_base + Callback);

	if (auto detour_buffer_rva = main_pe.get_export_ptr(4))
	{
		auto DetourBuffer = mainmod_base + detour_buffer_rva;
		auto ProcessDeleteCallBack = main_pe.get_export_ptr(6);
		auto ProcessDeleteOriginal = main_pe.get_export_ptr(7);

		if (ProcessDeleteCallBack && ProcessDeleteOriginal)
		{
			if (auto PspExitProcessCode = FindPatternConstexprR2(ntos_page_range, "49 89 86 ? ? ? ? 49 8B D6 41 8A CF E8"))
			{
				const auto PspExitProcess = RVA(PspExitProcessCode, 18);

				mainmod_ctx->ProcessDeleteAddress = PspExitProcess;

                const auto UsedBytes = Hook::Detour::Simple::Build(
					PspExitProcess,
					mainmod_base + ProcessDeleteCallBack,
					reinterpret_cast<u64*>(mainmod_base + ProcessDeleteOriginal),
					DetourBuffer,
					&mainmod_ctx->ProcessDeletePatchBytes[0],
					&mainmod_ctx->ProcessDeleteBytesNum);

				DetourBuffer += UsedBytes + (0x10 - (UsedBytes % 0x10));
			}
		}

		auto TerminateProcessCallBack = main_pe.get_export_ptr(8);
		auto TerminateProcessOriginal = main_pe.get_export_ptr(9);

		if (TerminateProcessCallBack && TerminateProcessOriginal)
		{
			if (auto CallTerminateProcess = FindPatternConstexprR2(ntos_page_range, "E8 ? ? ? ? BA 50 73 54 65 ? 8B ? 8B ? E8 ? ? ? ? ? 3B"))
			{
				auto PspTerminateProcess = RVA(CallTerminateProcess, 5);

				mainmod_ctx->TerminateProcessAddress = PspTerminateProcess;

				const auto UsedBytes = Hook::Detour::Simple::Build(
					PspTerminateProcess,
					mainmod_base + TerminateProcessCallBack,
					reinterpret_cast<u64*>(mainmod_base + TerminateProcessOriginal),
					DetourBuffer,
					&mainmod_ctx->TerminateProcessPatchBytes[0],
					&mainmod_ctx->TerminateProcessBytesNum);

			    DetourBuffer += UsedBytes + (0x10 - (UsedBytes % 0x10));
			}
		}

		{
			auto PreprocessFault = RVA(kdTrapRegisters, 5);

			mainmod_ctx->PreprocessFaultAddress = PreprocessFault;
			Hook::Detour::Simple::Build(
				PreprocessFault,
				mainmod_base + main_pe.get_export_ptr(2),
				reinterpret_cast<u64*>(mainmod_base + main_pe.get_export_ptr(3)),
				DetourBuffer,
				&mainmod_ctx->PreprocessFaultPatchBytes[0],
				&mainmod_ctx->PreprocessFaultBytesNum);
		}
	}
}


//void OnLoadSecureKernel(u64 SecureKernel)
//{
//    // ReSharper disable once IdentifierTypo
//    // ReSharper disable once CppInconsistentNaming
//    pe_file SKPE(SecureKernel, true);
//	auto SkTextSect = SKPE.find_sect_by_name(E(".text")).second;
//	const auto SkTextRange = module_range_t(reinterpret_cast<pb>(SecureKernel) + SkTextSect.va, SkTextSect.va_size);
//}


stl::fixed_queue<std::pair<pb, u32>, 44> BootLogoPatches;
shithook BgpGxParseBitmapDetour;
u64 BgpGxParseBitmapFn_hk(u64 a1, u64 a2)
{
	//com_printf("BgpGxParseBitmap");

	BgpGxParseBitmapDetour.set_state(false);

	reinterpret_cast<void(*)(const wchar_t*)>(BgDisplayStringFn)(E(L"FECURITY IS HERE. HAPPY NEW YEAR."));

	while (!BootLogoPatches.empty())
	{
		auto [Address, Value] = BootLogoPatches.dequeue();

		//com_printf("pop [%p][%x]", Address, Value);

		*reinterpret_cast<u32*>(Address) = Value;
	}

	//com_printf("cleaned");


	return BgpGxParseBitmapDetour.call_org(&boot_logo_bytes[0], a2);
}

void spoof_boot_logo(std::pair<pb, u32> img_range)
{
	BgDisplayStringFn = RVA(FindPatternConstexprR2(img_range, "B9 16 27 00 00 E8 ? ? ? ? 48 8B C8 E8"), 18);

	if (const auto BgpGxParseBitmapFn = RVA(FindPatternConstexprR2(img_range, "E8 ? ? ? ? 8B D8 85 C0 78 1D 48 8B 4C"), 5))
	{
		pb BootImgPatch, BootImgPatch2;
		do {
			BootImgPatch = FindPatternConstexprR2(img_range, "42 42 52 54");
			BootImgPatch2 = FindPatternConstexprR2(img_range, "42 47 52 54");
			if (BootImgPatch) {
				auto& i = *reinterpret_cast<u32*>(BootImgPatch);
				//com_printf("push [%p][%X]", BootImgPatch, i);
				BootLogoPatches.push({ BootImgPatch, i });
				i = 0xFACEDEAD;
			}
			if (BootImgPatch2) {
				auto& i = *reinterpret_cast<u32*>(BootImgPatch2);
				//com_printf("push [%p][%X]", BootImgPatch2, i);
				BootLogoPatches.push({ BootImgPatch2, i });
				i = 0xFACEDEAD;
			}
		} while (BootImgPatch || BootImgPatch2);

		BgpGxParseBitmapDetour.install_hook(BgpGxParseBitmapFn, BgpGxParseBitmapFn_hk);
	}
}

//inline void* GetVariable_hk(wchar_t* VariableName, GUID* VendorGuid, UINT32* Attributes, size_t* DataSize, void* Data)
//{
//	GetVariableDetour.set_state(false);
//    const auto hr = GetVariableDetour.call_org<void*>(VariableName, VendorGuid, Attributes, DataSize, Data);
//	GetVariableDetour.set_state(true);
//
//	if (hr != nullptr)
//		return hr;
//
//	//constexpr GUID EfiGlobalVariable = { 0x8be4df61 ,0x93ca ,0x11d2 , {0xaa, 0x0d, 0x00, 0xe0, 0x98, 0x03, 0x2b, 0x8c} };
//
//	const GUID& Guid = *VendorGuid;
//	if (//InlineIsEqualGUID(EfiGlobalVariable, Guid) &&
//		fstring<wchar_t*>(L"SecureBoot").compare(VariableName, true, true))
//	{
//		com_printf("SecureBoot %d", *static_cast<bool*>(Data));
//		*static_cast<bool*>(Data) = true;
//	}
//
//	if(mapper_ctx.RunWithSpoofer)
//	{
//		if (fstring<wchar_t*>(L"PlatformData").compare(VariableName, true, true))
//		{
//			com_printf("PlatformData %d", *DataSize);
//
//			auto RandomComponent = Stl::Random(mapper_ctx.RandomSeed);
//			const auto BufferSize = *DataSize;
//			for (size_t i = 0; i < BufferSize; ++i)
//			{
//				RandomComponent.NextSeed();
//				RandomComponent.AddSeed(static_cast<uint8_t*>(Data)[i]);
//				static_cast<uint8_t*>(Data)[i] = RandomComponent.NextByte();
//			}
//		}
//	}
//
//	return hr;
//}
//


//0xE0000014
//0xE0000017

u64 winload_loadimg_hk(
	u64 a1, u64 a2, u64 a3, u64 a4,
	u64 a5, u64 a6, u64 a7, u64 a8,
	u64 a9, u64 a10, u64 a11, u64 a12,
	u64 a13, u64 a14, u64 a15, u64 a16,
	u64 a17, u64 a18, u64 a19, u64 a20)
{
	auto get_ldr_entry = [&](const char* name) ainl
	{
		if (IsAddrValid(a2) && IsAddrValid(a2 + 64)) {
			if (reinterpret_cast<fstring<wchar_t>*>(a2)->contain(E("Windows")) &&
				reinterpret_cast<fstring<wchar_t>*>(a2)->contain(name)) {
				return *reinterpret_cast<PLDR_DATA_TABLE_ENTRY*>(a8);
			}
		}

		if (IsAddrValid(a3) && IsAddrValid(a3 + 64)) {
			if (reinterpret_cast<fstring<wchar_t>*>(a3)->contain(E("Windows")) &&
				reinterpret_cast<fstring<wchar_t>*>(a3)->contain(name)) {
				return *reinterpret_cast<PLDR_DATA_TABLE_ENTRY*>(a9);
			}
		}
		
		return static_cast<PLDR_DATA_TABLE_ENTRY>(nullptr);
	};

	//call org
	winload_loadimg_detour.set_state(false);
    const auto ret = winload_loadimg_detour.call_org<u64>(a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20);

	/*com_init();
	com_printf("0");*/
	
	if (const auto ntos_ldr = get_ldr_entry(E("ntoskrnl.exe")); ntos_ldr && ntos_ldr->DllBase && !ntos_base)
	{
		com_init();
		ntos_base = ntos_ldr->DllBase;
#ifdef PROD
		pb t1 = nullptr;
		const auto ret = BlUtlGetAcpiTable(&t1, 0x54445046ull);
		if (ret == STATUS_SUCCESS)
#endif 
			OnLoadNtoskrnl();
	}

	if (const auto hvloader_ldr = get_ldr_entry(E("hvloader.dll")); hvloader_ldr && hvloader_ldr->DllBase)
	{
		/*constexpr u64 _16mb_alloc11 = 16777216; 
		constexpr u64 _pages_count_pre_alloc = _16mb_alloc11 / PAGE_4KB;
		pb PageBuffer = nullptr;

		BlMmAllocatePagesInRange(&PageBuffer, _pages_count_pre_alloc, 0xE000002B, 0x120000, 0, 0, 0);
		*/
		//hv_payload_buffer = reinterpret_cast<u64>(PageBuffer);


		/*com_init();
		com_printf("1");*/

		mapper_ctx.HvPayLoad = hv_payload_buffer;
        const auto TransferExecToHv = RVA(FindPatternConstexprS1(hvloader_ldr->DllBase, ".text", "48 8B 51 10") + 8, 5);
		hvloader_exec_hv.install_hook(TransferExecToHv, hvloader_exec_hv_hk);
	}

	if (const auto hv_ldr = get_ldr_entry(E("hv.exe")); hv_ldr && hv_ldr->DllBase)
	{
		com_init();

		mapper_ctx_hv.RandomSeed = fecurity::stl::crypto::joaat_rt_sized(postmap_ctx->serial, 2048);


		const auto hv_base = hv_ldr->DllBase;
		auto hv_pe = pe_file(hv_base);

		hv_entry_point = hv_pe.nt_hdr64->OptionalHeader.AddressOfEntryPoint;
		hyperv_va_sz = hv_pe.nt_hdr64->OptionalHeader.SizeOfImage;
		//auto hyperv_real_load_base = hv_pe.nt_hdr64->OptionalHeader.ImageBase;
		//TODO: REWORK UNTIL 14 DECEMBER HV BASE TO NEWEST

		const auto get_vcpu_fn = RVA(FindPatternConstexprS1(hv_base, ".text", "E8 ? ? ? ? 48 8D ? ? B9 06 00 08 00"), 5);

		pb HyperVisorModule;
		pb HvExitHandler;
		auto Vendor = GetCPUVendor();
		if(Vendor.AuthenticAMD())
		{
			if (const auto AmdExitHandler = FindPatternConstexprS1(hv_base, ".text", "E8 ? ? ? ? 48 89 04 24 E9"))
			{
				const auto VmcsBaseCode = FindPatternConstexprS1(hv_base, ".text",
					"00 65 48 8B 04 25 ? ? ? ? 48 8B 88 ? ? ? ? 48 8B 81 ? ? ? ? 48 8B") + 1;


				__memcpy(&mapper_ctx_hv.GetVmcbShellCode[0], &VmcsBaseCode[0],
					VmcsBaseCode[25] == 0x08 ? 26 : 23);

				if (VmcsBaseCode[25] == 0x08)
					mapper_ctx_hv.GetVmcbShellCode[25] = 0;

				mapper_ctx_hv.GetVmcbShellCode[VmcsBaseCode[25] == 0x08 ? 26 : 23] = 0xC3;

				HvExitHandler = AmdExitHandler;

				com_printf("Amd %p", HvExitHandler);

				HyperVisorModule = &hypevisor_amd_raw_bytes[0];
				FMemEnc(HyperVisorModule, hypevisor_amd_raw_bytes_sz, HyperVisorModule);

			}
		}
		else if (Vendor.GenuineIntel())
		{
			HvExitHandler = FindPatternConstexprS1(hv_base, ".text", "E8 ? ? ? ? E9 ? ? ? ? 41 83 BD");
			if (!HvExitHandler)
				HvExitHandler = FindPatternConstexprS1(hv_base, ".text", "E8 ? ? ? ? 83 3E 1B 74 08");
			if (!HvExitHandler)
				HvExitHandler = FindPatternConstexprS1(hv_base, ".text", "E8 ? ? ? ? E9 ? ? ? ? ? 8B 4D ? 48 33 CC");

			HyperVisorModule = &hypevisor_intel_raw_bytes[0];
			FMemEnc(HyperVisorModule, hypevisor_intel_raw_bytes_sz, HyperVisorModule);

			{// EPT Violation
				u8 jmp_strong[] = { MOV_RAX_VAL64_BYTES, JMP_RAX_BYTES };

				auto EptViolation = FindPatternConstexprS1(hv_base, ".text", "E8 ? ? ? ? 90 E9 ? ? ? ? 48 8D 4D 8F");
				if (!EptViolation)
					EptViolation = FindPatternConstexprS1(hv_base, ".text", "E8 ? ? ? ? EB 24 83");
				if (!EptViolation)
					EptViolation = FindPatternConstexprS1(hv_base, ".text", "E8 ? ? ? ? E9 ? ? ? ? ? 83 ? 31");

				mapper_ctx_hv.Handler2.Handler = RVA(EptViolation, 5) - hv_base;
				*(u64*)&jmp_strong[2] = hv_payload_base1 + pe_file(HyperVisorModule, false).get_export_ptr(2);
				auto jmp_strong_ptr = FindPatternConstexprS1(hv_base, ".text", "CC CC CC CC CC CC CC CC CC CC CC CC");
				__memcpy(jmp_strong_ptr, &jmp_strong, sizeof jmp_strong);
				*reinterpret_cast<i32*>(EptViolation + 1) = static_cast<i32>(jmp_strong_ptr - (EptViolation + 5));
			}

			//{
			//	pb vmx_ept_ptr = FindPatternConstexprS1(hv_base, ".text", "BA 1A 20 00 00 0F 79 11 C3");
			//	pb vmx_ept_ptr22 = FindPatternConstexprS1(hv_base, ".text", "B8 1A 20 00 00 0F 78 C0");

			//	__memset(vmx_ept_ptr22, 0xCC, 8);

			//	auto jmp_strong_ptr = FindPatternConstexprS1(
			//		hv_base, ".text", "CC CC CC CC CC CC CC CC CC CC CC CC");
			//	u8 jmp_strong[] = { MOV_RAX_VAL64_BYTES, JMP_RAX_BYTES };
			//	*(u64*)&jmp_strong[2] = hv_payload_base1 + pe_file(HyperVisorModule, false).get_export_ptr(2);//"HandleEptPointer"
			//	__memcpy(jmp_strong_ptr, jmp_strong, sizeof jmp_strong);

			//	auto fixCall = i32(jmp_strong_ptr - (vmx_ept_ptr + 5));
			//	*(i32*)(vmx_ept_ptr + 1) = fixCall;
			//	vmx_ept_ptr[0] = 0xE8;
			//}

			//com_printf("Intel %p", HvExitHandler);
		}

		pe_file hv_paste_pe(HyperVisorModule, false);

		u8 jmp_strong[] = { 0x48, 0xB8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xE0 };
		*(u64*)&jmp_strong[2] = hv_payload_base1 + hv_paste_pe.get_entry_point();
		auto jmp_strong_ptr = FindPatternConstexprS1(hv_base, ".text", "CC CC CC CC CC CC CC CC CC CC CC CC");
		__memcpy(jmp_strong_ptr, &jmp_strong, sizeof jmp_strong);

		

#if !defined(PROD) && defined(USE_IDT_HOOKS)
		auto hyperv_idt_base = RVA(FindPatternConstexprS1(hv_base, ".text", "0F 01 1D"), 7) + 2;
		hyperv_idt_base = *(u64*)hyperv_idt_base - hyperv_real_load_base; //fixup addr
		//hook IDT[BP]
		{
			auto hyperv_idt_dt = *(u64*)(hv_base + hyperv_idt_base + (1/*DT*/ * 0x10));
			hyperv_idt_dt = hv_base + (hyperv_idt_dt - hyperv_real_load_base); //fixup addr
			
			auto hyperv_idt_bp = *(u64*)(hv_base + hyperv_idt_base + (3/*BP*/ * 0x10));
			hyperv_idt_bp = hv_base + (hyperv_idt_bp - hyperv_real_load_base); //fixup addr
			
			u8 jmp_strong1[] = { JMP_VAL64_BYTES, 0, 0, 0, 0, 0, 0, 0, 0 };
			*(u64*)&jmp_strong1[6] = hv_payload_base1 + pe_file(HyperVisorModule, false).get_export_ptr(3); //hv_mod::export_handle_bp.rva;
			com_printf("BP %p", *(u64*)&jmp_strong1[6]);

			__memcpy((pb)hyperv_idt_bp, &jmp_strong1, sizeof(jmp_strong1));
			__memcpy((pb)hyperv_idt_dt, &jmp_strong1, sizeof(jmp_strong1));
		}

		//hook IDT[PF]
		{
			auto hyperv_idt_pf = *(u64*)(hv_base + hyperv_idt_base + (14/*PF*/ * 0x10));
			hyperv_idt_pf = hv_base + (hyperv_idt_pf - hyperv_real_load_base); //fixup addr
			
			//hook IDT[PF]
			u8 jmp_strong2[] = { JMP_VAL64_BYTES, 0, 0, 0, 0, 0, 0, 0, 0 };
			*(u64*)&jmp_strong2[6] = hv_payload_base1 + pe_file(HyperVisorModule, false).get_export_ptr(4); //hv_mod::export_handle_pf.rva;
			com_printf("PF %p", *(u64*)&jmp_strong2[6]);
			__memcpy((pb)hyperv_idt_pf, &jmp_strong2, sizeof(jmp_strong2));
		}
#endif


		/*u8 jmp_strong[] = { 0x48, 0xB8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xE0 };
		*(u64*)&jmp_strong[2] = hv_payload_base1 + hv_paste_pe.nt_hdr64->OptionalHeader.AddressOfEntryPoint;
		auto jmp_strong_ptr = FindPatternConstexprS1(hv_base, ".text", "CC CC CC CC CC CC CC CC CC CC CC CC");
		__memcpy(jmp_strong_ptr, &jmp_strong, sizeof jmp_strong);*/

		mapper_ctx_hv.VCpuRequest = reinterpret_cast<decltype(mapper_ctx_hv.VCpuRequest)>(get_vcpu_fn - hv_base);
		mapper_ctx_hv.OriginalHandler.Handler = RVA(HvExitHandler, 5) - hv_base;
		mapper_ctx_hv.exit_handler_key = 0xfacedead11223344;

        const auto fixCall = static_cast<i32>(jmp_strong_ptr - (HvExitHandler + 5));
		*reinterpret_cast<i32*>(HvExitHandler + 1) = fixCall;
	}
	
	/*if (const auto SecureKernel = get_ldr_entry(E("securekernel.exe")); SecureKernel && SecureKernel->DllBase)
	{
		com_init();
		com_printf("securekernel.exe %p", SecureKernel->DllBase);

		OnLoadSecureKernel(SecureKernel->DllBase);
	}*/


	winload_loadimg_detour.set_state(true);
	/*if (!need_rehook)
	{
		get_image_size_detour.set_state(false);
	}*/

	return ret;
}


shithook load_winload_detour;
u64 load_winload_hk(pv a1, pb img_base, size_t img_size, pv a4, pv a5)
{
	load_winload_detour.set_state(false);
	pe_file winload_pe(img_base, true);

    const auto BlImgGetPEImageSizeFn = winload_pe.get_export_ptr(E("BlImgGetPEImageSize"));
    const auto BlLdrLoadImageFn = winload_pe.get_export_ptr(E("BlLdrLoadImage"));

	BlMmAllocatePagesInRange = reinterpret_cast<decltype(BlMmAllocatePagesInRange)>(winload_pe.get_export_ptr(E("BlMmAllocatePagesInRange")));
	BlMmAllocatePhysicalPagesInRange = reinterpret_cast<decltype(BlMmAllocatePhysicalPagesInRange)>(winload_pe.get_export_ptr(E("BlMmAllocatePhysicalPagesInRange")));
	BlMmFreePhysicalPages = reinterpret_cast<decltype(BlMmFreePhysicalPages)>(winload_pe.get_export_ptr(E("BlMmFreePhysicalPages")));
	BlUtlGetAcpiTable = reinterpret_cast<decltype(BlUtlGetAcpiTable)>(winload_pe.get_export_ptr(E("BlUtlGetAcpiTable")));
	BlUtlCheckSum = reinterpret_cast<decltype(BlUtlCheckSum)>(winload_pe.get_export_ptr(E("BlUtlCheckSum")));
	BlMmMapPhysicalAddressEx = reinterpret_cast<decltype(BlMmMapPhysicalAddressEx)>(winload_pe.get_export_ptr(E("BlMmMapPhysicalAddressEx")));
	BlMmUnmapVirtualAddressEx = reinterpret_cast<decltype(BlMmUnmapVirtualAddressEx)>(winload_pe.get_export_ptr(E("BlMmUnmapVirtualAddressEx")));


	auto img_range = std::pair{ img_base, static_cast<u32>(img_size) };
	spoof_boot_logo(img_range);

	if(mapper_ctx.RunWithSpoofer)
	{
		auto BlUtlCopySmBiosTableFn = RVA(FindPatternConstexprR2(img_range, "AC DE 48 00 ? ? ? ? E8"), 13);

		Efi::LocalRandomSeed = mapper_ctx.RandomSeed;
		Efi::LocalRandomComponent.SetSeed(mapper_ctx.RandomSeed);

		//if(mapper_ctx.LogicalProcessorCount == 0xFFFFAAC)
		BlUtlCopySmBiosTableDetour.install_hook(BlUtlCopySmBiosTableFn, BlUtlCopySmBiosTable_hk);
	}

	if(auto OslpInitializeFeatureSettingsFn = RVA(FindPatternConstexprR2(img_range, "8B C6 E8 ? ? ? ? E8 ? ? ? ? 84"), 7))
	{
		auto Range = std::pair{ (pb)OslpInitializeFeatureSettingsFn, 0x1000ui32 };
		auto FeatureSet = FindPatternConstexprR2(
			Range,
			"0F BA F3 0D ? ? ? F0 00 00 00 89 ? ? ? 00 00");

		FeatureSettingsOffset = *reinterpret_cast<uint32_t*>(FeatureSet + 13);
		OslpInitializeFeatureSettingsDetour.install_hook(OslpInitializeFeatureSettingsFn, OslpInitializeFeatureSettings);
	}

	/*if (const auto EfiGetVariableFn = RVA(FindPatternConstexprR2(img_range, "48 8D 0D ? ? ? ? E8 ? ? ? ? 85 C0 ? ? 83 0D"), 12))
	{
		GetVariableDetour.install_hook(EfiGetVariableFn, GetVariable_hk);
	}*/
	
	get_image_size_detour.install_hook(BlImgGetPEImageSizeFn, get_image_size_hk);
	winload_loadimg_detour.install_hook(BlLdrLoadImageFn, winload_loadimg_hk);
	
	return load_winload_detour.call_org(a1, img_base, img_size, a4, a5);
}


EFI_STATUS	 bootkit_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE* SystemTable)
{
	com_init();

	//init
	uefi_init(SystemTable);
    const auto img_info = uefi_get_loaded_module_by_hanle(ImageHandle);

	UINT32 HiberbootStateAttr;
	EFI_GUID EfiVarGuidLocal = {
		0xba57e015,
		0x65b3,
		0x4c3c,
		{
			0xb2,
			0x74,
			0x65,
			0x91,
			0x92,
			0xf6,
			0x99,
			0xe3
		}
	};

	UINTN DataSize = 8; u64 BugCheckParameter1 = 0;
	gRT->GetVariable((CHAR16*)(E(L"BugCheckParameter1")), &EfiVarGuidLocal, &HiberbootStateAttr, &DataSize, &mapper_ctx_hv.boot_guid);
	gRT->SetVariable((CHAR16*)(E(L"BugCheckParameter1")), &EfiVarGuidLocal, HiberbootStateAttr, DataSize, &BugCheckParameter1);
	gBS->AllocatePool(EfiRuntimeServicesCode, 16777216, reinterpret_cast<void**>(&hv_payload_buffer));
	//gBS->AllocatePool(EfiRuntimeServicesCode, 20 * PAGE_4KB, reinterpret_cast<void**>(&SmBiosTableCopy));

	hv_payload_buffer_size = 0x1000000 - PAGE_4KB - PAGE_4KB;//16777216 - (hv_payload_buffer & 0xfff);

	hv_payload_buffer -= hv_payload_buffer & 0xfff;
	hv_payload_buffer += PAGE_4KB;

	
	/*com_printf("Resources %p %p", 
		(reinterpret_cast<uint8_t*>(&bootkit_main) + mapper_ctx.ApplicationResourcesOffsetFromEntry), 
		mapper_ctx.ApplicationResourcesOffsetFromEntry);*/

#ifndef PROD
	/*com_printf("Payload %p", hv_payload_buffer);
	com_printf("BugCheckParameter1 %p", mapper_ctx_hv.boot_guid._64[0]);
	com_printf("BugCheckParameter1_ %p", mapper_ctx.BootGuid._64[0]);
	mapper_ctx_hv.boot_guid._64[0] = mapper_ctx.BootGuid._64[0];*/
#endif

	/*mapper_ctx_hv.boot_guid._64[1] = mapper_ctx_hv.boot_guid._64[0];
	mapper_ctx_hv.boot_guid._64[0] = mapper_ctx.BootGuid._64[0];*/

	const auto restore_state = bootmgr_file_restore(
		img_info,
		mapper_ctx_hv.boot_guid._64[0] != mapper_ctx.BootGuid._64[0]);

	if (mapper_ctx_hv.boot_guid._64[0] != mapper_ctx.BootGuid._64[0])
	{
		gRT->ResetSystem(EfiResetWarm, EFI_SUCCESS, 0, NULL);
		return EFI_SUCCESS;
	}

	if(restore_state != 2)
	{
		gRT->ResetSystem(EfiResetWarm, EFI_SUCCESS, 0, NULL);
		return EFI_SUCCESS;
	}


	/*auto ApplicationResources = reinterpret_cast<FApplicationResource*>(reinterpret_cast<uint8_t*>(&bootkit_main) + mapper_ctx.ApplicationResourcesOffsetFromEntry);
        com_printf("ApplicationResources.Size %d bytes", ApplicationResources->GetSize());
        com_printf("ApplicationResources.Files %d", ApplicationResources->GetFilesNum());*/

	/*if (auto HelloWorld = ApplicationResources->Find("Example 1"))
	{
		com_printf("HelloWorld Size %d", HelloWorld->GetSize());
	}

	if (auto LargeBuffer = ApplicationResources->Find("LargeBuffer"))
	{
		com_printf("LargeBuffer Size %d", LargeBuffer->GetSize());
	}*/

	{
		EFI_GUID  gEfiMpServiceProtocolGuid = EFI_MP_SERVICES_PROTOCOL_GUID;
		EFI_MP_SERVICES_PROTOCOL* MP = nullptr;
		if (gBS->LocateProtocol(&gEfiMpServiceProtocolGuid, NULL, reinterpret_cast<void**>(&MP)) == EFI_SUCCESS)
		{
			UINTN NumberOfProcessors;
			UINTN NumberOfEnabledProcessors;
			MP->GetNumberOfProcessors(MP, &NumberOfProcessors, &NumberOfEnabledProcessors);
			mapper_ctx.LogicalProcessorCount = static_cast<i32>(NumberOfEnabledProcessors);
			//com_printf("LogicalProcessorCount %d", mapper_ctx.LogicalProcessorCount);
		}
	}

	
	
	//static_assert(DBG_COM_PORT_ADDR == 0x2F8);

	//find bootmg*!ImgFwStartBootApplication
	std::pair<pb, u32> img_range{ (pb)img_info->ImageBase, img_info->ImageSize };
	auto ImgFwStartBootApplication = (u64)FindPatternConstexprR2(img_range, "89 46 1C 48 8D 05");
	if (!ImgFwStartBootApplication)
		return EFI_SUCCESS;


	//range check ImgFwStartBootApplication in bootmg*
	ImgFwStartBootApplication = RVA(ImgFwStartBootApplication + 3, 7);
	if ((ImgFwStartBootApplication < (u64)img_range.first) &&
		(ImgFwStartBootApplication > (u64)img_range.first + img_range.second)) {
		return EFI_SUCCESS;
	}

	//range check ImgArchStartBootApplication in bootmg*
    const auto ImgArchStartBootApplication = RVA(ImgFwStartBootApplication, 5);
	if ((ImgArchStartBootApplication < (u64)img_range.first) &&
		(ImgArchStartBootApplication > (u64)img_range.first + img_range.second)) {
		return EFI_SUCCESS;
	}

	spoof_boot_logo(img_range);

	mapper_ctx_hv.boot_guid._64[1] = mapper_ctx.BootGuid._64[1];

	//hook bootmg*!ImgArchStartBootApplication
	
	load_winload_detour.install_hook(ImgArchStartBootApplication, load_winload_hk);

	return EFI_SUCCESS;
}