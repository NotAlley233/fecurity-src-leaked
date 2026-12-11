bool privilege_mgr(const char* name, bool enable) {
	HANDLE hToken;
	TOKEN_PRIVILEGES Priv; Priv.PrivilegeCount = 1;
	FC(advapi32, OpenProcessToken, (HANDLE)-1, TOKEN_ALL_ACCESS, &hToken);
	Priv.Privileges[0].Attributes = enable ? SE_PRIVILEGE_ENABLED : 0;
	auto ret = FC(advapi32, LookupPrivilegeValueA, nullptr, name, &Priv.Privileges[0].Luid);
	FC(advapi32, AdjustTokenPrivileges, hToken, false, &Priv, sizeof(Priv), nullptr, nullptr);
	FC(kernel32, CloseHandle, hToken);
	return ret;
}

//memory
auto mem_alloc(u32 size, u32 prot = PAGE_READWRITE) {
	return 	FC(kernel32, VirtualAlloc, 0, size, MEM_COMMIT, prot);
}

auto mem_free(pv ptr) {
	return 	FC(kernel32, VirtualFree, ptr, 0, MEM_RELEASE);
}

//string
auto get_unc_str(const wchar_t* str) {
	UNICODE_STRING unc_str;
	unc_str.Length = ((fstring<wchar_t>*)str)->size_bytes(false);
	unc_str.MaximumLength = unc_str.Length + 2;
	unc_str.Buffer = (wchar_t*)str;
	return unc_str;
}

//obj attr
auto get_obj_attr(UNICODE_STRING* unc_str) {
	OBJECT_ATTRIBUTES ObjectAttributes{};
	ObjectAttributes.Attributes = OBJ_CASE_INSENSITIVE;
	ObjectAttributes.Length = 48;
	ObjectAttributes.ObjectName = unc_str;
	return ObjectAttributes;
}

//svc
auto get_svc_list(int ServiceState, int ServiceType = SERVICE_DRIVER)
{
    auto ServicesManager = FC(advapi32, OpenSCManagerA, 0, 0, SC_MANAGER_ALL_ACCESS);

    DWORD BytesNeeded, ServicesCount;

    FC(advapi32, EnumServicesStatusExA,
        ServicesManager, SC_ENUM_PROCESS_INFO, ServiceType,
        ServiceState, NULL, 0, &BytesNeeded, &ServicesCount,
        NULL, NULL);

    auto ServicesList = (ENUM_SERVICE_STATUS_PROCESSA*)mem_alloc(BytesNeeded);

    FC(advapi32, EnumServicesStatusExA,
        ServicesManager, SC_ENUM_PROCESS_INFO, ServiceType,
        ServiceState, (PBYTE)ServicesList, BytesNeeded, &BytesNeeded, &ServicesCount,
        NULL, NULL);

    FC(advapi32, CloseServiceHandle, ServicesManager);

    return std::pair(ServicesList, ServicesCount);
}

//bootmgr
auto get_bootfw_part()
{
	HKEY Control;
	FC(advapi32, RegOpenKeyA, HKEY_LOCAL_MACHINE, E("SYSTEM\\CurrentControlSet\\Control"), &Control);

	char BootPath[64]{};
	DWORD PathSz1 = 64;
	FC(advapi32, RegGetValueA, Control, 0, E("FirmwareBootDevice"), RRF_RT_REG_SZ, nullptr, BootPath, &PathSz1);
	FC(kernel32, CloseHandle, Control);

	fstring<wchar_t, 256> bootmgr_drive_path(E(L"\\??\\GLOBALROOT\\ArcName\\"));
	bootmgr_drive_path.add_str(BootPath);
	return bootmgr_drive_path;
}

void bootmgr_no_cert_patch(pv image, u32 size, u32* patch_list) {
	for (size_t i{}; i < size - 4; ++i) {
		auto& val = *(u32*)((pb)image + i);
		if (val == 0xC0000428) {
			*patch_list++ = i;
			val = 0;
		}
	}
}

//exit
inl void force_exit(int delaySec = 4) {
	FC(kernel32, Sleep, delaySec * 1000);
	FC(kernel32, ExitProcess, 0);
}

inl void force_reboot() {
	auto priv = xorstr("SeShutdownPrivilege");
	privilege_mgr(priv.crypt_get(), true);
	FC(ntdll, NtShutdownSystem, ShutdownReboot);
	privilege_mgr(priv.get(), false);
}

//print
void text_print(const char* Str, u16 color = ConsoleColor::White, bool exit = false) {
	
	auto hConsole = FC(kernelbase, GetStdHandle, STD_OUTPUT_HANDLE);

	//set color
	CONSOLE_SCREEN_BUFFER_INFO ConsolePrev;
	FC(kernel32, GetConsoleScreenBufferInfo, hConsole, &ConsolePrev);
	FC(kernel32, SetConsoleTextAttribute, hConsole, color);
	FC(kernel32, SetConsoleOutputCP, CP_UTF8);
	
	//write text
	DWORD Bytes = __strlen(Str);
	FC(kernel32, WriteConsoleA, hConsole, Str, Bytes, &Bytes, nullptr);

	//restore colors
	FC(kernel32, SetConsoleTextAttribute, hConsole, ConsolePrev.wAttributes);
	
	if (exit) {
		force_exit();
	}
}

__forceinline void print_docs_link(int SleepSeconds = 0, const char* Link = nullptr)
{
	if(Link)
	{
		FC(shell32, ShellExecuteA, nullptr, E("open"), Link, nullptr, nullptr, SW_SHOWNORMAL);
	}

	text_print(E("\n\tVisit website with instructions: https://fecurity.cloud/guide/\n"), White);

	if (SleepSeconds)
	{
		FC(kernel32, Sleep, SleepSeconds * 1000);
	}
	FC(kernel32, Sleep, 4000);
	FC(kernel32, ExitProcess, 0);
}

void gen_rnd_str(wchar_t* RndStr)
{
	int RndLen = (__rand() % 12) + 8;

	for (int i = 0; i < RndLen; i++) {
		switch (__rand() % 3) {
			case 0: {
				RndStr[i] = ((char)('A' + __rand() % 26));
			} break;

			case 1: {
				RndStr[i] = ((char)('a' + __rand() % 26));
			} break;

			case 2: {
				RndStr[i] = ((char)('0' + __rand() % 10));
			} break;
		}
	}

	RndStr[RndLen] = 0;
}

void lock_console(bool Switch) {
#ifdef PROD
	HWND Wnd = FC(kernel32, GetConsoleWindow);
	FC(user32, EnableWindow, Wnd, !Switch);
#endif
}
