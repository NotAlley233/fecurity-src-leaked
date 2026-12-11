//DBG Help
#pragma once

#ifdef DEBUG
#define floatPres 4
#define wsp(a) DbgPrintEx(0, 0, "\n[dbg] WSTR:%d %ws\n", __LINE__, (a))
#define hp(a) DbgPrintEx(0, 0, "\n[dbg]:%d ULL_HEX: 0x%p\n", __LINE__, (a))
#define ulp(a) DbgPrintEx(0, 0, "\n[dbg]:%d DW_HEX: 0x%X\n", __LINE__, (a))
#define sp(a) DbgPrintEx(0, 0, "\n[dbg]:%d STR: %s\n",  __LINE__, (a))
#define dp(a) DbgPrintEx(0, 0, "\n[dbg]:%d DEC: %d\n",  __LINE__, (a))
#define fmtp(...) DbgPrintEx(0, 0,  __VA_ARGS__)
#else
#define wsp(a)
#define hp(a)
#define ulp(a)
#define sp(a)
#define dp(a)
#define fmtp(...)
#define fp(a)
#define v2p(a)
#define v3p(a)

#endif

//ptr utils
template <typename Type>
inl Type EPtr(Type Ptr) {
//#ifndef DEBUG
//	auto Key = (ULONG64)SharedUserData->Cookie *
//		SharedUserData->Cookie *
//		SharedUserData->Cookie *
//		SharedUserData->Cookie;
//	return (Type)((ULONG64)Ptr ^ Key);
//#else
	return (Type)((ULONG64)Ptr);
//#endif
}

template<typename Ret = void*, typename FnT, typename... ArgT>
inl Ret CallPtr(FnT Fn, ArgT... Args) {
	typedef Ret(*ShellFn)(ArgT...);
	return ((ShellFn)Fn)(Args...);
}

//kernel memory
inl auto KAlloc(u32 Size, bool exec = false) {
	auto Buff = (pb)ImpCall(ExAllocatePoolWithTag, exec ? NonPagedPool : NonPagedPoolNx, Size, 'KgxD');
	__memzero(Buff, Size);
	return std::pair(Buff, Size);
}

inl void KFree(std::pair<pb, u32> Alloc) {
	__memzero(Alloc.first, Alloc.second);
	ImpCall(ExFreePoolWithTag, Alloc.first, 'KgxD');
}

inl void KFree(auto AllocPtr) {
	ImpCall(ExFreePoolWithTag, AllocPtr, 'KgxD');
}

//basic utils
noinl auto FindSection(pv ModBase, const char* Name)
{
	PIMAGE_SECTION_HEADER Sect = nullptr;

	//get & enum sections
	auto NT_Header = NT_HEADER32(ModBase);
	if (NT_Header->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC)
	{
		//x64 module
		auto NT_Header1 = NT_HEADER(ModBase);
		Sect = IMAGE_FIRST_SECTION(NT_Header1);
	}

	else { //x86 module
		Sect = IMAGE_FIRST_SECTION(NT_Header);
	}

	for (PIMAGE_SECTION_HEADER pSect = Sect; pSect < Sect + NT_Header->FileHeader.NumberOfSections; pSect++)
	{
		//copy section name
		char SectName[9]{};
		*(u64*)&SectName[0] = *(u64*)&pSect->Name[0];

		if (((fstring<char>*)SectName)->compare(Name, false, true)) {
			auto sectAddr = (pb)((u64)ModBase + pSect->VirtualAddress);
			u32 SSize = SizeAlign(max(pSect->Misc.VirtualSize, pSect->SizeOfRawData));
			return std::pair(sectAddr, SSize); //sect addr, sect va size
		}
	}

	//err - no section found
	return std::pair((pb)nullptr, (u32)0);
}

inl auto FindPattern_(auto Module, const char* SectName = E(".text"))
{
	pv addr;
	if constexpr (std::is_same<decltype(Module), std::pair<pb, u32>>::value) {
		addr = Module.first;
	}
	else {
		addr = (pv)Module;
	}

	auto ret = FindSection(addr, SectName);
	return ret;
}

#define FindPattern(a, pat, ...) FindPatternConstexprR2(FindPattern_(a, __VA_ARGS__), pat)

auto NQSI(SYSTEM_INFORMATION_CLASS Class) {
	ULONG ret_size = 1024 * 1024;
	auto pInfo = KAlloc(ret_size);
	ImpCall(ZwQuerySystemInformation, Class, pInfo.first, ret_size, &ret_size);
	return pInfo;
}

#include <utils/pe/pe_file.hpp>

noinl pv GetProcAddress(auto Module, const char* Name)
{
	u64 addr;
	if constexpr (std::is_same<decltype(Module), std::pair<pb, u32>>::value) {
		addr = (u64)Module.first;
	}
	else {
		addr = (u64)Module;
	}

	//TODO: xuy
	//pe_file f;
	//f.parse(addr, 0, 1);
	//return (pv)f.get_export_ptr(Name);

	//parse headers
	PIMAGE_EXPORT_DIRECTORY ExportDir = nullptr;

	auto NT_Header = NT_HEADER32(addr);
	if (NT_Header->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC)
	{
		//x64 module
		auto NT_Header1 = NT_HEADER(addr);
		ExportDir = (PIMAGE_EXPORT_DIRECTORY)(addr +
			NT_Header1->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress);
	}

	else { //x86 module											 
		ExportDir = (PIMAGE_EXPORT_DIRECTORY)(addr +
			NT_Header->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress);
	}

	//process records
	for (ULONG i = 0; i < ExportDir->NumberOfNames; ++i)
	{
		//get ordinal & name
		auto Ordinal = ((u16*)(addr + ExportDir->AddressOfNameOrdinals))[i];
		auto ExpName = (const char*)(addr + ((u32*)(addr + ExportDir->AddressOfNames))[i]);

		//check export name
		if (((fstring<char>*)ExpName)->compare(Name, false, true)) {
			return (pv)(addr + ((u32*)(addr + ExportDir->AddressOfFunctions))[Ordinal]);
		}
	}

	//no export
	return nullptr;
}

inl void Sleep(int msec, bool high_pres = false)
{
	LARGE_INTEGER delay;
	delay.QuadPart = -10000i64 * msec;
	ImpCall(KeDelayExecutionThread, KernelMode, false, &delay);
}

//process utils
inl PEPROCESS AttachToProcess(HANDLE PID)
{
	//get eprocess
	PEPROCESS Process = nullptr;
	if (ImpCall(PsLookupProcessByProcessId, PID, &Process) || !Process)
		return nullptr;

	//take process lock
	if (ImpCall(PsAcquireProcessExitSynchronization, Process))
	{
		//process lock failed
		ImpCall(ObfDereferenceObject, Process);
		return nullptr;
	}

	//attach to process
	ImpCall(KeAttachProcess, Process);
	return Process;
}

inl void DetachFromProcess(PEPROCESS Process)
{
	//check valid process
	if (Process != nullptr)
	{
		//de-attach to process
		ImpCall(KeDetachProcess);

		//cleanup & process unlock
		ImpCall(ObfDereferenceObject, Process);
		ImpCall(PsReleaseProcessExitSynchronization, Process);
	}
}

auto GetUserModuleBase(const char* ModName, bool Wait = true, PEPROCESS Process = ImpCall(IoGetCurrentProcess), bool force64 = false)
{
	int TryCnt = Wait ? 8000 : 1;

	while (TryCnt--)
	{
		PPEB32 pPeb32 = (PPEB32)ImpCall(PsGetProcessWow64Process, Process);
		if (pPeb32 && !force64)
		{
			if (!pPeb32->Ldr) {
				goto pSleep;
			}

			for (PLIST_ENTRY32 pListEntry = (PLIST_ENTRY32)((PPEB_LDR_DATA32)pPeb32->Ldr)->InLoadOrderModuleList.Flink;
				pListEntry != &((PPEB_LDR_DATA32)pPeb32->Ldr)->InLoadOrderModuleList;
				pListEntry = (PLIST_ENTRY32)pListEntry->Flink) {
				PLDR_DATA_TABLE_ENTRY32 pEntry = CONTAINING_RECORD(pListEntry, LDR_DATA_TABLE_ENTRY32, InLoadOrderLinks);
				if (((fstring<wchar_t>*)pEntry->BaseDllName.Buffer)->compare(ModName, true, true)) {
					return std::pair((pb)pEntry->DllBase, (u32)pEntry->SizeOfImage);
				}
			}
		}

		else {
			PPEB PEB = ImpCall(PsGetProcessPeb, Process);
			if (!PEB->Ldr) {
				goto pSleep;
			}

			for (PLIST_ENTRY pListEntry = PEB->Ldr->InLoadOrderModuleList.Flink;
				pListEntry != &PEB->Ldr->InLoadOrderModuleList;
				pListEntry = pListEntry->Flink) {
				PLDR_DATA_TABLE_ENTRY pEntry = CONTAINING_RECORD(pListEntry, LDR_DATA_TABLE_ENTRY, InLoadOrderLinks);
				if (((fstring<wchar_t>*)pEntry->BaseDllName.Buffer)->compare(ModName, true, true)) {
					return std::pair((pb)pEntry->DllBase, (u32)pEntry->SizeOfImage);
				}
			}
		}

	pSleep:
		Sleep(200);
	}

	return std::pair((pb)nullptr, (u32)0);
}

inl pv UAlloc(ULONG Size, ULONG Protect = PAGE_READWRITE, bool load = true) {
	PVOID AllocBase = nullptr; SIZE_T SizeUL = SizeAlign(Size);
	#define LOCK_VM_IN_RAM 2
	#define LOCK_VM_IN_WORKING_SET 1
	if (!ImpCall(ZwAllocateVirtualMemory, ZwCurrentProcess(), &AllocBase, 0, &SizeUL, MEM_COMMIT, Protect)) {
		//ZwLockVirtualMemory(ZwCurrentProcess(), &AllocBase, &SizeUL, LOCK_VM_IN_WORKING_SET | LOCK_VM_IN_RAM);
		if (load) {
			__memzero(AllocBase, SizeUL);
		}
		//memset(AllocBase, 0, SizeUL);
	}
	return AllocBase;
}

inl void UFree(PVOID Ptr) {
	SIZE_T SizeUL = 0;
	ImpCall(ZwFreeVirtualMemory, ZwCurrentProcess(), &Ptr, &SizeUL, MEM_RELEASE);
}

auto GetEThread(u32 id) {
	PETHREAD th11{};
	if (!ImpCall(PsLookupThreadByThreadId, (HANDLE)id, &th11)) {
		ImpCall(ObfDereferenceObject, th11);
		return th11;
	}

	return (PETHREAD)nullptr;
}

//kernel utils
bool ForceWriteMdl(DWORD64 Address, PVOID Stub, ULONG Length)
{
	auto mdl = ImpCall(IoAllocateMdl, (void*)Address, Length, 0, 0, 0);

	ImpCall(MmBuildMdlForNonPagedPool, mdl);
	PVOID remap = (PVOID*)ImpCall(MmMapLockedPages, mdl, KernelMode);

	//if (!remap)
	//{
	//	ImpCall(IoFreeMdl, mdl);
	//	return false;
	//}

	__memcpy((PUCHAR)remap, (PUCHAR)Stub, Length);

	ImpCall(MmUnmapLockedPages, remap, mdl);
	ImpCall(IoFreeMdl, mdl);

	return true;
}

PEPROCESS GetProcessWModule(const char* ProcName, const char* ModName, PVOID* WaitModBase = nullptr)
{
	//get process list
	PEPROCESS EProc = nullptr;
	auto info = NQSI(SystemProcessInformation);
	PSYSTEM_PROCESS_INFO pInfo = (PSYSTEM_PROCESS_INFO)info.first, pInfoCur = pInfo;

	while (true)
	{
		//get process name
		const wchar_t* ProcessName = pInfoCur->ImageName.Buffer;
		if (ImpCall(MmIsAddressValid, (PVOID)ProcessName))
		{
			//check process name
			if (StrICmp(ProcName, ProcessName, true))
			{
				//attach to process
				PEPROCESS Process = AttachToProcess(pInfoCur->UniqueProcessId);
				if (Process != nullptr)
				{
					//check wait module
					PVOID ModBase = GetUserModuleBase(ModName).first;
					if (ModBase)
					{
						//check save modbase
						if (WaitModBase)
							*WaitModBase = ModBase;

						EProc = Process;
						break;
					}

					//failed, no wait module
					DetachFromProcess(Process);
				}
			}
		}

		//goto next process entry
		if (!pInfoCur->NextEntryOffset) break;
		pInfoCur = (PSYSTEM_PROCESS_INFO)((ULONG64)pInfoCur + pInfoCur->NextEntryOffset);
	}

	//cleanup
	KFree(info);
	return EProc;
}

PVOID GetKernelModuleBase(const char* ModName, ULONG* ModSize = nullptr)
{
	//get module list
	auto info = NQSI(SystemModuleInformation);
	auto ModuleList = (PSYSTEM_MODULE_INFORMATION)info.first;

	//process module list
	PVOID ModuleBase = 0;
	for (ULONG64 i = 0; i < ModuleList->ulModuleCount; i++) {
		const auto& Module = ModuleList->Modules[i];
		if (StrICmp(&Module.ImageName[Module.ModuleNameOffset], ModName, true)) {
			ModuleBase = Module.Base;
			if (ModSize) {
				*ModSize = Module.Size;
			} break;
		}
	}

	//cleanup
	KFree(info);
	return ModuleBase;
}

//
class UStack
{
private:
	u64 ptr;
	u64 cur_ptr;

public:
	template <typename TypeT>
	UStack(TypeT Ptr, u32 Size, u32 Align) {
		cur_ptr = ptr = (u64)Ptr + Size - Align;
	}

	void Clear() {
		cur_ptr = ptr;
	}

	template <typename TypeT = u64>
	TypeT& PushStackVar(const TypeT& val = TypeT{}) {
		cur_ptr -= sizeof(TypeT);
		*(TypeT*)cur_ptr = val;
		return *(TypeT*)cur_ptr;
	}
};

//FMem v3.3
class FMem
{
private:
	typedef u32 defPtr;

	inline static u64 func;
public:
	inline static u64 thSameFlagsOff;



	//private:
	inline static constexpr bool AllowKMemory = true;

	//internal funcs
	static noinl bool SafeMemCpy(pv dst, pv src, u32 sz, int line = 0)
	{
		if ((((uptr)dst) < 0x10000) ||
			(((uptr)src) < 0x10000)) {
			sp("inv");
			hp(src);
			hp(dst);
			dp(line);
			return false;
		}

		struct bullshit {
			u64 dst_addr;
			u32 _0xffffffff;
			char zero[17];
			bool error;
		};

		typedef NTSTATUS(__fastcall* memcp1)(bullshit* _shitDst, pv src, u32 size);
		auto g = (memcp1)func;

		bullshit call_data{};
		call_data.dst_addr = (u64)dst;
		call_data._0xffffffff = 0xffffffff;

		allow_kmode_patch(true);
		g(&call_data, src, sz);
		allow_kmode_patch(false);

		//if (call_data.error) {
		//	//ulp(src);
		//	//__asm {
		//	//	ud2
		//	//}
		//}

		return !call_data.error;
	}

	template <typename AddrType>
	inl static bool check_va(AddrType addr, size_t size, const int cnt = 1) {
		if ((size > (size * cnt)) ||
			((u64)addr > ((u64)addr + size)) ||
			(((u64)addr + size) > 0x7FFFFFFF0000)) {
			return false;
		} return true;
	}

	inl static void allow_kmode_patch(bool sw) {
		if (AllowKMemory) {
			auto& sameFlags = *(u32*)((u64)KeGetCurrentThread() + thSameFlagsOff);
			sameFlags = std::bitset<32>(sameFlags).set(10, sw).to_ulong();
		}
	}

	//init main
	static void Init() {
		if (AllowKMemory) {
			thSameFlagsOff = *(u32*)(FindPattern(Kbase2, "44 8B 83 ? ? ? ? 41 0F") + 3);
		}

		func = (u64)FindPattern(Kbase2, "48 89 5C 24 ? 48 89 4C 24 ? 57 48 83 EC 20 41", E("PAGE"));
		//exptForceRet = (u64)FindPattern(Kbase2, "33 C0 EB 00 C3") + 2;
	}

	//memset
	/*template <typename AddrType>
	inl static void MemSet(AddrType dst, size_t size, u8 fill = 0) {
		allow_kmode_patch(true);
		if (AllowKMemory || check_va(dst, size)) {
			asm_handler((pv64)dst, fill, size, 2);
		} allow_kmode_patch(false);
	}

	template <typename AddrType>
	inl static void MemSet32(AddrType dst, size_t cnt, u32 fill = 0) {
		allow_kmode_patch(true);
		if (AllowKMemory || check_va(dst, cnt, 4)) {
			asm_handler((pv64)dst, fill, cnt, 3);
		} allow_kmode_patch(false);
	}*/

	//read
	template <typename AddrType1, typename AddrType2>
	inl static bool ReadArr(AddrType1 addr, AddrType2 arr, size_t size, int line = 0)
	{
		bool ret{};
		//allow_kmode_patch(true);
		if (AllowKMemory || check_va(addr, size)) {
			ret = SafeMemCpy((pv)arr, (pv)addr, size, line);
			//asm_handler((pv)arr, (pv)addr, size, 1);
		}
		//allow_kmode_patch(false);
		return ret;
	}

	template <typename ReadType = defPtr, typename AddrType>
	inl static ReadType Read(AddrType addr, size_t forceSize = 0, int line = 0) {
		ReadType ReadData{};
		ReadArr(addr, &ReadData, forceSize ? forceSize : sizeof(ReadType), line);
		return ReadData;
	}

	//write
	template <typename AddrType1, typename AddrType2>
	inl static void WriteArr(AddrType1 addr, AddrType2 arr, size_t size) {
		//allow_kmode_patch(true);
		if (AllowKMemory || check_va(addr, size)) {
			SafeMemCpy((pv)addr, (pv)arr, size);
			//asm_handler((pv)addr, (pv)arr, size, 1);
		} //allow_kmode_patch(false);
	}

	template <typename WriteType, typename AddrType>
	inl static void Write(AddrType addr, const WriteType& data, size_t forceSize = 0) {
		WriteArr(addr, &data, forceSize ? forceSize : sizeof(WriteType));
	}

	template <typename AddrType>
	inl static bool IsValid(AddrType addr)
	{
		//
		if (((uptr)addr) < 0x10000) {
			return false;
		}

		u8 test_byte;
		return ReadArr(addr, &test_byte, 1);
	}
};

bool WriteBuffToFile(const wchar_t* path, pv buff, u32 size)
{
	OBJECT_ATTRIBUTES obAttr = { 0 };
	UNICODE_STRING manifestPathNt = { 0 };
	RtlInitUnicodeString(&manifestPathNt, path);
	InitializeObjectAttributes(&obAttr, &manifestPathNt, OBJ_KERNEL_HANDLE, NULL, NULL);

	HANDLE hFile = NULL;
	IO_STATUS_BLOCK statusBlock = { 0 };
	auto ret = ZwCreateFile(
		&hFile, FILE_WRITE_DATA | DELETE | SYNCHRONIZE, &obAttr,
		&statusBlock, NULL, FILE_ATTRIBUTE_NORMAL,
		FILE_SHARE_READ, FILE_SUPERSEDE, FILE_SYNCHRONOUS_IO_NONALERT, NULL, 0
	);

	if (NT_SUCCESS(ret)) {
		ZwWriteFile(hFile, NULL, NULL, NULL, &statusBlock, buff, (ULONG)size, NULL, NULL);
		ZwClose(hFile);
		return true;
	}

	return false;
}

#define FTimer(MsBias, Ret) { \
	static LARGE_INTEGER last_time{}; \
	LARGE_INTEGER time; \
	KeQuerySystemTime(&time); \
    if ((time.QuadPart - last_time.QuadPart) < (MsBias * 10000)) { \
		Ret; \
	} \
	last_time = time; \
}

void PostCallAssert(u32 assert) {
	_asm {
		mov rcx, assert
		int 3
	}
}

#include "utils/face_fs.hpp"

void WaitFS() {
	auto check_str = xorstr(L"\\SystemRoot\\System32\\combase.dll");
	UNICODE_STRING check_path_unc;
	check_path_unc.MaximumLength = check_str.size();
	check_path_unc.Buffer = (PWCH)check_str.crypt_get();
	check_path_unc.Length = check_path_unc.MaximumLength - 2;

	while (true) {
		Sleep(100);
		auto ret = face_fs::openfile(&check_path_unc, false, FILE_GENERIC_READ);
		if (ret) {
			__memzero(check_path_unc.Buffer, check_path_unc.Length);
			ImpCall(ZwClose, ret);
			break;
		}
	}
}

void WaitUserProcess() {
	while (true) {
		Sleep(100);
		auto waitPr = GetProcessWModule(E("explorer.exe"), E("ntdll.dll"));
		if (waitPr) {
			DetachFromProcess(waitPr);
			break;
		}
	}
}

void WaitServicesProcess() {
	while (true) {
		Sleep(100);
		auto waitPr = GetProcessWModule(E("services.exe"), E("ntdll.dll"));
		if (waitPr) {
			DetachFromProcess(waitPr);
			break;
		}
	}
}

void random_set(pb ptr, u32 sz) {
	for (u32 i{}; i < sz; ++i) {
		*(ptr + i) = __rand();
	}
}

void DiscardDrvData() {
	for (const auto& range : mapper_ctx.drv_discard_ranges) {
		random_set(range.first, range.second);
	}
}

void ProkekDrvData() {
	for (const auto& range : mapper_ctx.drv_protect_ranges) 
	{
		if (!range.first || !range.second)
			continue;

		for (size_t PageOffset = 0; PageOffset < range.second; PageOffset += PAGE_SIZE)
		{
			HyperVisorHidePage(reinterpret_cast<u64>(range.first) + PageOffset);

			/*uint64_t Test[4];
			ImpCall(memcpy, Test, range.first + PageOffset, sizeof(Test));
			if(Test[0] != 0 ||
				Test[1] != 0 || 
				Test[2] != 0 || 
				Test[3] != 0)
			{
				__debugbreak();
			}*/
		}
	}

	
}

#ifdef DEBUG
inline void handle_hv_debug(const wchar_t* Port)
{
	OBJECT_ATTRIBUTES obAttr = { 0 };
	UNICODE_STRING manifestPathNt = { 0 };
	RtlInitUnicodeString(&manifestPathNt, Port);
	InitializeObjectAttributes(&obAttr, &manifestPathNt, OBJ_KERNEL_HANDLE, NULL, NULL);
	
	HANDLE hFile = NULL;
	IO_STATUS_BLOCK statusBlock = { 0 };
	ZwCreateFile(
		&hFile, FILE_GENERIC_WRITE | FILE_GENERIC_READ, &obAttr,
		&statusBlock, NULL, FILE_ATTRIBUTE_NORMAL,
		FILE_SHARE_READ, FILE_OPEN, FILE_SYNCHRONOUS_IO_NONALERT, NULL, 0
	);

	//auto test = KAlloc(0x6000, 0);
	//while (true)
	//{
	//	__memzero(test.first, 0x6000);
	//	ZwReadFile(hFile, NULL, NULL, NULL, &statusBlock, test.first, (ULONG)1, NULL, NULL);
	//	sp(test.first);
	//	Sleep(1);
	//}
}
#else
inline void handle_hv_debug() {}
#endif

