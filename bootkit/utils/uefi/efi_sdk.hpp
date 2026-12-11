using EFI_AP_PROCEDURE = void*;

#include "edk2/MdePkg/Include/Uefi.h"
#include "edk2/MdePkg/Include/Protocol/LoadedImage.h"
#include "edk2/MdePkg/Include/Protocol/SimpleFileSystem.h"
#include "edk2/MdePkg/Include/Guid/FileInfo.h"
#include "edk2/MdePkg/Include/Protocol/GraphicsOutput.h"
#include "edk2/MdePkg/Include/Protocol/MpService.h"

#include "edk2/MdePkg/Include/IndustryStandard/SmBios.h"
#include "edk2/MdePkg/Include/Protocol/Smbios.h"

//#include "edk2/MdePkg/Include/IndustryStandard/SmBios.h"
//#include "edk2/MdePkg/Include/Pi/PiHob.h"
#include "uefi_internals.hpp"

EFI_SYSTEM_TABLE* gST;
EFI_BOOT_SERVICES* gBS;
EFI_RUNTIME_SERVICES* gRT;

inl void uefi_init(EFI_SYSTEM_TABLE* SystemTable) {
	gST = SystemTable;
	gBS = gST->BootServices;
	gRT = gST->RuntimeServices;
}

inl auto uefi_get_loaded_module_by_hanle(EFI_HANDLE ImageHandle) {
	EFI_LOADED_IMAGE* img_info;
	gBS->HandleProtocol(ImageHandle, &gEfiLoadedImageProtocolGuid, (pv*)&img_info);
	return img_info;
}

inl auto uefi_get_volume(EFI_HANDLE DeviceHandle) {
	EFI_FILE_HANDLE Volume;
	EFI_FILE_IO_INTERFACE* IOVolume;
	EFI_GUID fsGuid = EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID;
	gBS->HandleProtocol(DeviceHandle, &fsGuid, (pv*)&IOVolume);
	IOVolume->OpenVolume(IOVolume, &Volume);
	return Volume;
}

inl auto uefi_alloc_mem(u32 size) {
	std::pair<pv, UINTN> buff{};
	gBS->AllocatePool(EfiBootServicesData, size, (pv*)&buff.first);
	buff.second = size;
	return buff;
}

inl void uefi_free_mem(std::pair<pv, UINTN> buff) {
	if (buff.first && buff.second) {
		__memzero(buff.first, buff.second);
		gBS->FreePool(buff.first);
	}
}

inl auto uefi_get_file_info(EFI_FILE_PROTOCOL* File) {
	std::pair<EFI_FILE_INFO*, UINTN> finfo{}, finfo_err{};
	auto ret = File->GetInfo(File, &gEfiFileInfoGuid, &finfo.second, nullptr);
	if (ret == EFI_BUFFER_TOO_SMALL) {
		auto buff = uefi_alloc_mem(finfo.second);
		finfo.first = (EFI_FILE_INFO*)buff.first;
		if (!EFI_ERROR(File->GetInfo(File, &gEfiFileInfoGuid, &finfo.second, finfo.first))) {
			return finfo;
		}
		else {
			uefi_free_mem(buff);
		}
	}
	
	return finfo_err;
}

inl void uefi_set_file_info(EFI_FILE_PROTOCOL* File, pv info, u32 info_size) {
	File->SetInfo(File, &gEfiFileInfoGuid, info_size, info);
}

inl auto uefi_get_time() {
	EFI_TIME time;
	gST->RuntimeServices->GetTime(&time, nullptr);
	return time;
}

inl auto uefi_get_key() {
	EFI_INPUT_KEY Key{};
	gST->ConIn->ReadKeyStroke(gST->ConIn, &Key);
	return Key;
}

inl void uefi_clear_screen() {
	gST->ConOut->ClearScreen(gST->ConOut);
	gST->ConOut->SetCursorPosition(gST->ConOut, 0, 0);
}

inl bool uefi_set_resolution(int w, int h, UINTN* oldMode, EFI_GRAPHICS_OUTPUT_PROTOCOL** Protocol) //w, h = 0 (max resolution)
{
	EFI_GRAPHICS_OUTPUT_PROTOCOL* gop = nullptr;
	EFI_GUID GraphicsOutputProtocolGuid = EFI_GRAPHICS_OUTPUT_PROTOCOL_GUID;
	if (gBS->LocateProtocol(&GraphicsOutputProtocolGuid, nullptr, reinterpret_cast<pv*>(&gop)) || !gop) {
		return false;
	}

	*Protocol = gop;
	*oldMode = gop->Mode->Mode;
	UINTN best_i = gop->Mode->Mode;
	int best_w = gop->Mode->Info->HorizontalResolution;
	int best_h = gop->Mode->Info->VerticalResolution;
	w = (w <= 0 ? w < 0 ? best_w : 0x7fffffff : w);
	h = (h <= 0 ? h < 0 ? best_h : 0x7fffffff : h);

	for (UINT32 i = gop->Mode->MaxMode; i--;)
	{
        UINTN info_size;
		EFI_GRAPHICS_OUTPUT_MODE_INFORMATION* info = nullptr;
		if (EFI_ERROR(gop->QueryMode(gop, i, &info_size, &info))) {
			continue;
		}

		if (info_size < sizeof(*info)) {
			gBS->FreePool(info);
			continue;
		}

		int new_w = info->HorizontalResolution;
		int new_h = info->VerticalResolution;
		gBS->FreePool(info);

		const int new_missing = max(w - new_w, 0) + max(h - new_h, 0);
		const int best_missing = max(w - best_w, 0) + max(h - best_h, 0);
		if (new_missing > best_missing) {
			continue;
		}

		int new_over = max(-w + new_w, 0) + max(-h + new_h, 0);
		int best_over = max(-w + best_w, 0) + max(-h + best_h, 0);
		if (new_missing == best_missing && new_over >= best_over) {
			continue;
		}

		best_w = new_w;
		best_h = new_h;
		best_i = i;
	}

	if (best_i != gop->Mode->Mode) {
		gop->SetMode(gop, best_i);
		return true;
	}
	return false;
}

inl void uefi_write_str(const wchar_t* str) {
	gST->ConOut->OutputString(gST->ConOut, (CHAR16*)str);
}

inl void uefi_sleep(int ms) {
	gBS->Stall(ms);
}

inl INTN uefi_compare_guid(EFI_GUID* Guid1, EFI_GUID* Guid2)
{
	INT32* g1, * g2, r;

	g1 = (INT32*)Guid1;
	g2 = (INT32*)Guid2;

	r =  g1[0] - g2[0];
	r |= g1[1] - g2[1];
	r |= g1[2] - g2[2];
	r |= g1[3] - g2[3];

	return r;
};

inl EFI_STATUS uefi_get_system_configuration_table(EFI_GUID* TableGuid, PVOID* Table) {
	for (UINTN Index = 0; Index < gST->NumberOfTableEntries; Index++) {
		if (uefi_compare_guid(TableGuid, &(gST->ConfigurationTable[Index].VendorGuid)) == 0) {
			*Table = gST->ConfigurationTable[Index].VendorTable;
			return EFI_SUCCESS;
		}
	}

	return EFI_NOT_FOUND;
};