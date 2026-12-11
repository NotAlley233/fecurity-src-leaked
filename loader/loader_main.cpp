#include "globals.hpp"
extern unsigned char bootkit_raw_bytes[];
extern unsigned int bootkit_raw_bytes_sz;

void patch_boot_pe(std::pair<pv, u32>& raw_img, pe_file* bootkit_pe)
{
	//add new section
	u32 new_raw_img_size = raw_img.second;
	u32 new_sect_va_sz = bootkit_pe->nt_hdr64->OptionalHeader.SizeOfImage;
	auto new_sect = pe_add_sect(raw_img.first, raw_img.second, new_sect_va_sz, new_raw_img_size);

	//copy global mapctx -> bootkit mapctx
	auto ret = bootkit_pe->get_export_ptr(1/*mapper ctx*/);
	auto bootmapctx = bootkit_pe->rva2ptr<map_ctx_t*>(ret);
	__memcpy(bootmapctx, &mapper_ctx, sizeof(mapper_ctx));
	
	//append bootkit to main module
	pe_map_to_sect(raw_img.first, new_sect.second, new_sect.first, bootkit_pe);

	//set new raw size
	raw_img.second = new_raw_img_size;
}

//fstring<wchar_t>& to_fstring(const wchar_t* str)
//{
//	return *((fstring<wchar_t>*)str);
//}

bool get_boot_fbi(const wchar_t* str) 
{
	fstring<wchar_t, 128> fpath(str);
	auto testFile = xorstr("\\memtest.efi");
	auto file_name_off = ((fstring<wchar_t>*)str)->len();

	// ((fstring<wchar_t>*)str)->len();
	// to_fstring(str).len();

	bool IsFldr = true;
	for (int i = 0; i < 4; ++i) {
		switch (i) {
			case 0: fpath.add_str(E("\\EFI")); break;
			case 1: fpath.add_str(E("\\Microsoft")); break;
			case 2: fpath.add_str(E("\\Boot")); break;
			case 3: fpath.add_str(testFile.crypt_get()); IsFldr = false; break;
		}

		ffiles ffile(fpath.get(), IsFldr);
		if (!ffile.is_opened())
			return false;

		if (IsFldr) {
			mapper_ctx.boot_folders[i].set(true, ffile.get_fbi(), fpath.get(), file_name_off);
			continue;
		}
		
		auto fbi = ffile.get_fbi();
		auto new_path = fpath.at(fpath.len() - testFile.size() + 2);
		
		__strcpy(new_path, E("bootmgfw.efi"));
		mapper_ctx.boot_files[0].fbi = fbi;
		fpath.get(mapper_ctx.boot_files[0].path);
		
		__strcpy(new_path, E("bootmgr.efi"));
		mapper_ctx.boot_files[1].fbi = fbi;
		fpath.get(mapper_ctx.boot_files[1].path);

		mapper_ctx.boot_files[0].name_off = file_name_off; 
		mapper_ctx.boot_files[1].name_off = file_name_off;
	}

	return true;
}


void check_intel_support()
{
	auto HyperVisorVendorState = HviIsHypervisorVendorMicrosoft();
	if (HyperVisorVendorState != 0 && HyperVisorVendorState != 4 && HyperVisorVendorState != 1)
	{
		text_print(E("\tYour system has a third-party HyperVisor\n\n"), Yellow, false);
		text_print(E("\tRead the instructions in the section about \"Thirdparty Hypervisor\"\n"), White);
		print_docs_link();
	}

	char Buffer[0x40] = {};
	IntelGetProcessorName(Buffer);

	const auto FeatureInfo = CpuId::Intel::GetFeatureInformation();
	const bool AVX_Supported = CpuId::Intel::FeatureSupport::AdvancedVectorExtensions();
	const bool VMX_Supported = CpuId::Intel::GetFeatureInformation().VMX || HyperVisorVendorState == 4;
	const bool IsCPUSupported = VMX_Supported && FeatureInfo.XSAVE && FeatureInfo.MSR && FeatureInfo.PAE;

	text_print(E("\n\tComparing Your System Specifications:"), White);

	text_print(E("\n\tCPU: "), IsCPUSupported ? Green : LightRed); text_print(Buffer, White);

	ULONG MajorVersion, MinorVersion, BuildNumber = 0;
	FC(ntdll, RtlGetNtVersionNumbers, &MajorVersion, &MinorVersion, &BuildNumber);

	if(LOWORD(BuildNumber) >= 22000)
		MajorVersion = 11;

	auto WindowsVersion = fstring<char, 8>(); WindowsVersion.add_num(MajorVersion, false);

	text_print(E("\n\tWindows:                    "), Green);
	text_print(WindowsVersion.get(), White);

	auto BuildNumberStr = fstring<char, 8>();
	BuildNumberStr += '.';
	BuildNumberStr.add_num(LOWORD(BuildNumber), false);
	text_print(BuildNumberStr.get(), White);

	text_print(E("\n\tVirtual Machine Extensions: "), VMX_Supported ? Green : LightRed);
	text_print(VMX_Supported ? "Supported" : "Not supported", VMX_Supported ? White : LightRed);

	text_print(E("\n\tAdvanced Vector Extensions: "), AVX_Supported ? Green : LightRed);
	text_print(AVX_Supported ? "Supported" : "Not supported", AVX_Supported ? White : LightRed);

    const bool IsHyperVEnabled = (HyperVisorVendorState == 4 || HyperVisorVendorState == 1);
	text_print(E("\n\tMicrosoft HyperV:           "), IsHyperVEnabled ? Green : LightRed);
	text_print(IsHyperVEnabled ? "Enabled" : "Disabled", IsHyperVEnabled ? White : LightRed);

	if (!IsCPUSupported)
	{
		text_print(E("\n\n\tYour CPU not supported\n\n"), Red, false);
		text_print(E("\tRead the instructions in the section about \"CPU SUPPORT\"\n"), White);
		print_docs_link(6, E("https://fecurity.cloud/guide/#cpu-requirements"));
	}

	text_print(E("\n"), White);
}

void check_amd_support()
{
	auto HyperVisorVendorState = HviIsHypervisorVendorMicrosoft();
	if (HyperVisorVendorState != 0 && HyperVisorVendorState != 4 && HyperVisorVendorState != 1)
	{
		text_print(E("\tYour system has a third-party HyperVisor\n\n"), Yellow, false);
		text_print(E("\tRead the instructions in the section about \"Thirdparty Hypervisor\"\n"), White);
		print_docs_link();
	}

	char Buffer[0x40] = {};
	IntelGetProcessorName(Buffer);

	auto ExtendedFeatureInfo = CpuId::Amd::GetCPUExtendedFeatureInformation();

	const bool IsHyperVEnabled = (HyperVisorVendorState == 4 || HyperVisorVendorState == 1);
	const bool AVX_Supported = CpuId::Amd::GetCPUFeatureInformation().AVX;
	const bool SVM_Supported = ExtendedFeatureInfo.SVM || IsHyperVEnabled;
	const bool IsCPUSupported = SVM_Supported && ExtendedFeatureInfo.PAE && ExtendedFeatureInfo.MSR;

	text_print(E("\n\tComparing Your System Specifications:\n"), White);

	text_print(E("\n\tCPU: "), IsCPUSupported ? Green : LightRed); text_print(Buffer, White);

	ULONG MajorVersion, MinorVersion, BuildNumber = 0;
	FC(ntdll, RtlGetNtVersionNumbers, &MajorVersion, &MinorVersion, &BuildNumber);

	if (LOWORD(BuildNumber) >= 22000)
		MajorVersion = 11;

	auto WindowsVersion = fstring<char, 8>(); WindowsVersion.add_num(MajorVersion, false);

    const bool IsLegacyWindows10 = LOWORD(BuildNumber) < 19045;
    const bool IsLegacyWindows11 = LOWORD(BuildNumber) >= 22000 && LOWORD(BuildNumber) < 22621;

	text_print(E("\n\tWindows: "), Green);
	text_print(WindowsVersion.get(), IsLegacyWindows11 || IsLegacyWindows10 ? Yellow : White);

	auto BuildNumberStr = fstring<char, 8>();
	BuildNumberStr += '.';
	BuildNumberStr.add_num(LOWORD(BuildNumber), false);
	text_print(BuildNumberStr.get(), IsLegacyWindows11 || IsLegacyWindows10 ? Yellow : White);

	text_print(E("\n\tSupport Vector Machine:     "), SVM_Supported ? Green : LightRed);
	text_print(SVM_Supported ? "Supported" : "Not supported", SVM_Supported ? White : LightRed);

	text_print(E("\n\tAdvanced Vector Extensions: "), AVX_Supported ? Green : LightRed);
	text_print(AVX_Supported ? "Supported" : "Not supported", AVX_Supported ? White : LightRed);

	text_print(E("\n\tMicrosoft HyperV:           "), IsHyperVEnabled ? Green : LightRed);
	text_print(IsHyperVEnabled ? "Enabled" : "Disabled", IsHyperVEnabled ? White : LightRed);

	if (!IsCPUSupported)
	{
		text_print(E("\n\n\tYour CPU not supported\n\n"), Red, false);
		text_print(E("\tRead the instructions in the section about \"CPU SUPPORT\"\n"), White);
		print_docs_link(6, E("https://fecurity.cloud/guide/#cpu-requirements"));
	}


	text_print(E("\n\n\tAMD CPU UNDER DEVELOPMENT\n\n"), Red, false);
	text_print(E("\tRead the instructions in the section about \"CPU SUPPORT\"\n"), White);
	print_docs_link(6, E("https://fecurity.cloud/guide/#cpu-requirements"));

	text_print(E("\n\n"), White);

}

bool IsCPUAmd()
{
	return GetCPUVendor().AuthenticAMD();
}

bool IsCPUIntel()
{
	return GetCPUVendor().GenuineIntel();
}

void check_support()
{
	auto Vendor = GetCPUVendor();

    if(Vendor.AuthenticAMD())
	{
		return check_amd_support();
	}

	if (Vendor.GenuineIntel())
	{
		return check_intel_support();
	}
	
	text_print(E("\tYour CPU Support not implemented yet. "), Red);
	text_print(E("(Currently build no support for your CPU)\n"), White);
	print_docs_link(6, E("https://fecurity.cloud/guide/"));
}


//NTSTATUS NtSetSystemEnvironmentValueEx(PUNICODE_STRING ValueName, GUID* Guid, PVOID Buffer, SIZE_T BufferSize, UINT64 Type);

template<class T1, class T2, class T3, class T4, class T5 = uint64_t, class T6 = uint64_t>
__forceinline NTSTATUS SysCall(int id, T1 _1, T2 _2, T3 _3, T4 _4, T5 _5 = 0, T6 _6 = 0)
{
	register auto a1 asm("r10") = _1;
	register auto a3 asm("r8") = _3;
	register auto a4 asm("r9") = _4;

	NTSTATUS ret;
	asm("sub $64, %%rsp\n"
		"movq %[a5], 40(%%rsp)\n"
		"movq %[a6], 48(%%rsp)\n"
		"syscall\n"
		"add $64, %%rsp"
		:
	"=a"(ret),
		"=r"(a1),
		"=d"(_2),
		"=r"(a3),
		"=r"(a4)
		:
		"a"(id),
		"r"(a1),
		"d"(_2),
		"r"(a3),
		"r"(a4),
		[a5] "re"(_5),
		[a6] "re"(_6)
		:
		"xmm0", "xmm1",
		"xmm2", "xmm3",
		"xmm4", "xmm5",
		"rcx", "r11",
		"memory"
		);
	return ret;
}

__forceinline void MakeLinkTrace(u64 Value)
{
	u64 BugCheckParameter1_str[]{
		0x43006700750042,
		0x6B006300650068,
		0x61007200610050,
		0x6500740065006D,
		0x310072
	};

	GUID EfiVarGuidLocal = {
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

	UNICODE_STRING str1;
	str1.Buffer = (PWSTR)&BugCheckParameter1_str;
	str1.MaximumLength = 38;
	str1.Length = 36;

	for (int SyscallId = 0x1A9; SyscallId < 0x1BF; ++SyscallId)
	{
		SysCall(SyscallId, &str1, &EfiVarGuidLocal, &Value, 8ull, 7ull);
	}

	//text_print(fstring<char, 128>().format_cpp("NtSetSystemEnvironmentValueEx: {}\n", hex_t((pv)Status, true)), Red, false);

	/*for (u32 i = 0x1A9; i < 0x1BF; ++i) {
		_asm {
			sub rsp, 0xF0
			mov [rsp + 0xD8], rax
			mov rax, Value
			mov [rsp + 0xD0], r10
			mov [rsp + 0xC8], rdx
			mov [rsp + 0xC0], r8
			mov [rsp + 0xB8], r9
			mov [rsp + 0xB0], rax
			mov [rsp + 0xA8], r11
			mov [rsp + 0xA0], r12
			mov[rsp + 0x98], r13
			mov[rsp + 0x90], r14
			mov eax, i
		    lea r10, str1
		    lea rdx, EfiVarGuidLocal
			lea r8, [rsp + 0xB0]
		    mov r9, 8
		    mov qword ptr[rsp + 0x28], 7
		    syscall
			mov rax, [rsp + 0xD8]
			mov r10, [rsp + 0xD0]
			mov rdx, [rsp + 0xC8]
			mov r8, [rsp + 0xC0]
			mov r9, [rsp + 0xB8]
			mov r11, [rsp + 0xA8]
			mov r12, [rsp + 0xA0]
			mov r13, [rsp + 0x98]
			mov r14, [rsp + 0x90]
		    add rsp, 0xF0
		}
	}*/
	__memzero_secure(BugCheckParameter1_str, sizeof(BugCheckParameter1_str));
	__memzero_secure(&EfiVarGuidLocal, sizeof(EfiVarGuidLocal));
}


wchar_t* GetCmdOption(wchar_t** ArgumentBegin, wchar_t** ArgumentEnd, const fstring<wchar_t>& Option)
{
	wchar_t** itr = std::find_if(ArgumentBegin, ArgumentEnd, [&](wchar_t* InStr)
		{
			return __stricmp(InStr, Option.get());
		});
	if (itr != ArgumentEnd && ++itr != ArgumentEnd)
	{
		return *itr;
	}
	return nullptr;
}

inl int __wtoi(wchar_t* _StringNumber)
{
	int acum = 0;
	int factor = 1;
	if (*_StringNumber == '-') {
		factor = -1;
		_StringNumber++;
	}
	while (*_StringNumber && (*_StringNumber >= '0') && (*_StringNumber <= '9')) {
		acum = acum * 10;
		acum = acum + (*_StringNumber - 48);
		_StringNumber++;
	}
	return (factor * acum);
}

extern "C" int _fltused = 0;

#include <vector>
#include "Application/ApplicationResources.hpp"
#include <stl/cast.hpp>

int main()
{
#ifndef PROD
	*Conv<uint32_t*>(&mapper_ctx.serial) = (__rdtsc() * __rdtsc() * __rdtsc()) & 0xFFFFFFFF;
#endif

	float FlLicenseTimeLeftValue = 0.f;
	//init
	prep_system();

	//check system support
	check_support();

	//key mgmnt
	check_license(mapper_ctx.serial, FlLicenseTimeLeftValue);
	
	//setup & cleanup system
	clean_traces();

	mapper_ctx.SetTimeLeftInSeconds(FlLicenseTimeLeftValue);
	mapper_ctx.InjectionDelay = 0;
	mapper_ctx.RandomSeed = (__rdtsc() * __rdtsc() * __rdtsc()) & 0xFFFFFFFF;
	mapper_ctx.RunWithSpoofer = SPOOFER_ENABLED_BY_DEFAULT;
	mapper_ctx.RunMode = RUN_MODE;
	mapper_ctx.LaunchInVGKMode = false;

	for (auto& guid : mapper_ctx.GuidArray)
	{
		FC(rpcrt4, UuidCreate, &guid);
	}

	int ArgumentCount = 0;
	auto CommandLine = FC(kernel32, GetCommandLineW);
	if(const auto ArgC = FC(shell32, CommandLineToArgvW, FC(kernel32, GetCommandLineW), &ArgumentCount))
	{
		if(auto SpooferOption = GetCmdOption(ArgC, ArgC + ArgumentCount, E("-spoofer")))
		{
			mapper_ctx.RunWithSpoofer = fstring(SpooferOption).compare(E("true"));
		}

		if (auto SeedOption = GetCmdOption(ArgC, ArgC + ArgumentCount, E("-sid")))
		{
			mapper_ctx.RandomSeed = __wtoi(SeedOption);
		}

		if (auto SeedOption = GetCmdOption(ArgC, ArgC + ArgumentCount, E("-seed")))
		{
			mapper_ctx.RandomSeed = __wtoi(SeedOption);
		}

		if (auto SpooferOption = GetCmdOption(ArgC, ArgC + ArgumentCount, E("-winbuild")))
		{
			mapper_ctx.ForceCustomBuildNumber = true;
			mapper_ctx.CustomBuildNumber = min(max(__wtoi(SpooferOption), 18000), 24000);
		}

		if (auto SeedOption = GetCmdOption(ArgC, ArgC + ArgumentCount, E("-delay")))
		{
			mapper_ctx.InjectionDelay = __wtoi(SeedOption);
		}

		if (wcsstr(CommandLine, E(L"-vgk")))
		{
			mapper_ctx.LaunchInVGKMode = true;
		}

		if (wcsstr(CommandLine, E(L"-forcedump")))
		{
			mapper_ctx.ForceDump = TRUE;
		}

	    if (wcsstr(CommandLine, E(L"-nvidia_uuid")))
		{
			mapper_ctx.SpoofNVIDIAGuid = true;
		}
	}

	text_print(E("\n\tLaunch Configuration:\n"), White);
	text_print(E("\tBuiltin Spoofer:            "), White);
		
	if(mapper_ctx.RunWithSpoofer)
	{
		text_print(E("Included\n"), Green);
	}
	else
	{
		text_print(E("Disabled\n"), Red);
	}

	if (mapper_ctx.RunWithSpoofer)
	{
		text_print(E("\tSpoofer Seed:               "), White);
		text_print(fstring<char>().format_auto(mapper_ctx.RandomSeed, E("\n")), Green);
	}

    if (mapper_ctx.InjectionDelay)
	{
		text_print(E("\tCustom Injection Delay:     "), White);
		text_print(fstring<char>().format_auto(mapper_ctx.InjectionDelay, E("\n")), Green);
	}

	if(mapper_ctx.ForceCustomBuildNumber)
	{
		text_print(E("\tCustom Windows Version:     "), White);
		text_print(fstring<char>().format_auto(mapper_ctx.CustomBuildNumber, E("\n")), Green);
	}

	if (mapper_ctx.LaunchInVGKMode)
	{
		text_print(E("\tVanguard SecureBoot Avoid Method\n"), Yellow);
	}

	if (wcsstr(CommandLine, E(L"-forcedump")))
	{
		mapper_ctx.ForceDump = TRUE;
		text_print(E("\tRequest Tamper Save Dump to "), LightRed);
		text_print(E("\"C:\\\\dumps\\\"\n"), Yellow);
	}

	if(mapper_ctx.SpoofNVIDIAGuid)
	{
		text_print(E("\tNVIDIA GPU UUID SPOOF:      "), Yellow);
		text_print(E("ENABLED\n"), Green);
	}

	text_print(E("\n\tPlease wait... JIT Worker preparing BUILD.\n\n"));
	//Create boot id linker

	union
	{
		GUID _;
		uint64_t _64[2];
	} BootGuidRandom;
	BootGuidRandom._64[0] = __rdtsc();
	BootGuidRandom._64[1] = __rdtsc() * __rdtsc();

	//get boot path 
	auto bootfw_part = get_bootfw_part();

	//get boot files info
	if (!get_boot_fbi(bootfw_part.get())) {
		text_print(E("\tBoot files not found!\n\n"), Red, false);
		text_print(E("\tRead the instructions in the section about \"BOOT FILES NOT FOUND\"\n"), White);
		print_docs_link(6, E("https://fecurity.cloud/guide/launch.html#boot-files-cant-be-found"));
	}

	//open boot files
	lock_console(true);
	ffiles bootmgr_file(mapper_ctx.boot_files[1].path);
	ffiles bootmgfw_file(mapper_ctx.boot_files[0].path);
	if (!bootmgr_file.is_opened() || !bootmgfw_file.is_opened()) {
		bootmgfw_file.close();
		bootmgr_file.close();
		lock_console(false);
		text_print(E("\tBoot files cannot be opened!\n\n"), Red, false);
		text_print(E("\tRead the instructions in the section about \"BOOT FILES CANNOT BE OPENED\"\n"), White);
		print_docs_link(6, E("https://fecurity.cloud/guide/launch.html#boot-files-cant-be-found"));
	}




	//read boot files
	auto bootmgr_buff = bootmgr_file.read_file(41943040/*40mb*/);
	auto bootmgfw_buff = bootmgfw_file.read_file(41943040/*40mb*/);
	
	//parse pe files
	pe_file bootmgfw_pe(bootmgfw_buff.first);
	pe_file bootmgr_pe(bootmgr_buff.first);
	
	//check loaded cheat
	if ((bootmgr_pe.find_sect_by_name(E(".reloc")).second.va_size > 2097152/*2mb*/) ||
		(bootmgfw_pe.find_sect_by_name(E(".reloc")).second.va_size > 2097152/*2mb*/)) {
		bootmgr_file.close();
		bootmgfw_file.close();
		lock_console(false);
		text_print(E("\tProgram already launched! (Bootmanager Corrupted) ( Repair or Reinstall Windows :(( )\n\n"), Red, false);
		text_print(E("\tRead the instructions in the section about \"PROGRAM ALREADY LAUNCHED\"\n"), White);
		print_docs_link(6, E("https://fecurity.cloud/guide/launch.html#program-has-already-been-launched"));
	}

	/*{
		fstring<char, 36> Test__;
		Test__.format_cpp("Test {}\n", hex_t(BootGuidRandom._64[0]));
		text_print(Test__.get(), White);
	}*/


	MakeLinkTrace(BootGuidRandom._64[0]);

	/*{
		fstring<char, 36> Test__;
		Test__.format_cpp("Test2 {}\n", hex_t(BootGuidRandom._64[0]));
		text_print(Test__.get(), White);
	}*/

	//backup bootfile's header
	__memcpy(mapper_ctx.boot_files[1].nt_headers, bootmgr_buff.first, 0x1000/*4kb*/);
	__memcpy(mapper_ctx.boot_files[0].nt_headers, bootmgfw_buff.first, 0x1000/*4kb*/);
	
	//backup bootfile's size
	mapper_ctx.boot_files[1].size = bootmgr_buff.second;
	mapper_ctx.boot_files[0].size = bootmgfw_buff.second;
	mapper_ctx.BootGuid._ = BootGuidRandom._;

	text_print(E("\tAfter restarting the computer, launch the game!"));
	text_print(E("(Preparing build... ETA: 2-4mins... WAIT...)\n\n"), Yellow);
	text_print(E("\tDONT REBOOT MANUALLY!!! (IF U HAVE BSOD, PLEASE RETRY. THEN CONTACT WITH SUPPORT)"), Yellow);

	//patch cert checks
	bootmgr_no_cert_patch(bootmgr_buff.first, bootmgr_buff.second, mapper_ctx.boot_files[1].unpatch_offs);
	bootmgr_no_cert_patch(bootmgfw_buff.first, bootmgfw_buff.second, mapper_ctx.boot_files[0].unpatch_offs);
	
	//bootkit decrypt & bootkit pe parse

	auto bootkit_dll_ptr = (pb)bootkit_raw_bytes;
	FMemEnc(bootkit_dll_ptr, bootkit_raw_bytes_sz, bootkit_dll_ptr);
	pe_file bootkit_pe(bootkit_dll_ptr);

	//std::vector BootKitFile(&bootkit_raw_bytes[0], &bootkit_raw_bytes[bootkit_raw_bytes_sz]);
	//FMemEnc(BootKitFile.data(), bootkit_raw_bytes_sz, BootKitFile.data());
	//auto Application = GetApplicationResourceManager<FApplicationResourceManagerRuntime>(&BootKitFile);
	//std::vector<uint8_t> LargeBuffer(10 << 18, 1);
	//Application.Insert("Example 1", "HELLO WORLD", sizeof("HELLO WORLD"));
	//Application.Insert("LargeBuffer", LargeBuffer.data(), LargeBuffer.size());

	//pe_file bootkit_pe(BootKitFile.data());
	//mapper_ctx.ApplicationResourcesOffsetFromEntry = FApplicationResource::GetDeltaFromEntryPoint(BootKitFile.data(), false);
	
	//patch bootfile's
	patch_boot_pe(bootmgr_buff, &bootkit_pe);
	patch_boot_pe(bootmgfw_buff, &bootkit_pe);
	
	//write patched bootfile's
	bootmgr_file.write_file(bootmgr_buff.first, bootmgr_buff.second);
	bootmgfw_file.write_file(bootmgfw_buff.first, bootmgfw_buff.second);
	
	//restore boot file times
	bootmgfw_file.fbi = mapper_ctx.boot_files[0].fbi;
	bootmgr_file.fbi = mapper_ctx.boot_files[1].fbi;
	
	//cleanup
	bootmgr_file.close();
	bootmgfw_file.close();
	//BootKitFile.clear();
	lock_console(false);
	
	//std::ofstream f1("test1.dll", std::ios::binary);
	//f1.write((char*)bootmgr_buff.first, bootmgr_buff.second);
	//f1.close();
	//std::ofstream f2("test2.dll", std::ios::binary);
	//f2.write((char*)bootmgfw_buff.first, bootmgfw_buff.second);
	//f2.close();
	//while (true)
	//{
	//	__noop();
	//}
	//MessageBoxA(0, 0, 0, 0);
	//system("pause");
	
	
	force_reboot();
	force_exit(0);
	return 0;
}