typedef struct _LDR_DATA_TABLE_ENTRY
{
	LIST_ENTRY InLoadOrderLinks;
	LIST_ENTRY InMemoryOrderLinks;
	LIST_ENTRY InInitializationOrderLinks;
	PVOID DllBase;
	PVOID EntryPoint;
	ULONG SizeOfImage;
	UNICODE_STRING FullDllName;
	UNICODE_STRING BaseDllName;
	ULONG Flags;
	USHORT LoadCount;
	USHORT TlsIndex;
	LIST_ENTRY HashLinks;
	ULONG TimeDateStamp;
} LDR_DATA_TABLE_ENTRY, *PLDR_DATA_TABLE_ENTRY;

typedef struct _PEB_LDR_DATA
{
	ULONG Length;
	UCHAR Initialized;
	PVOID SsHandle;
	LIST_ENTRY InLoadOrderModuleList;
	LIST_ENTRY InMemoryOrderModuleList;
	LIST_ENTRY InInitializationOrderModuleList;
} PEB_LDR_DATA, *PPEB_LDR_DATA;

typedef struct _PEB
{
	UCHAR InheritedAddressSpace;
	UCHAR ReadImageFileExecOptions;
	UCHAR BeingDebugged;
	UCHAR BitField;
	PVOID Mutant;
	PVOID ImageBaseAddress;
	PPEB_LDR_DATA Ldr;
	PVOID ProcessParameters;
	PVOID SubSystemData;
	PVOID ProcessHeap;
	PVOID FastPebLock;
	PVOID AtlThunkSListPtr;
	PVOID IFEOKey;
	PVOID CrossProcessFlags;
	PVOID KernelCallbackTable;
	ULONG SystemReserved;
	ULONG AtlThunkSListPtr32;
	PVOID ApiSetMap;
} PEB, *PPEB;

typedef struct _SYSTEM_THREAD_INFORMATION
{
	LARGE_INTEGER KernelTime;
	LARGE_INTEGER UserTime;
	LARGE_INTEGER CreateTime;
	ULONG WaitTime;
	PVOID StartAddress;
	CLIENT_ID ClientId;
	KPRIORITY Priority;
	LONG BasePriority;
	ULONG ContextSwitches;
	ULONG ThreadState;
	KWAIT_REASON WaitReason;
}SYSTEM_THREAD_INFORMATION, *PSYSTEM_THREAD_INFORMATION;

typedef struct _SYSTEM_PROCESS_INFO
{
	ULONG NextEntryOffset;
	ULONG NumberOfThreads;
	LARGE_INTEGER WorkingSetPrivateSize;
	ULONG HardFaultCount;
	ULONG NumberOfThreadsHighWatermark;
	ULONGLONG CycleTime;
	LARGE_INTEGER CreateTime;
	LARGE_INTEGER UserTime;
	LARGE_INTEGER KernelTime;
	UNICODE_STRING ImageName;
	KPRIORITY BasePriority;
	HANDLE UniqueProcessId;
	HANDLE InheritedFromUniqueProcessId;
	ULONG HandleCount;
	ULONG SessionId;
	ULONG_PTR UniqueProcessKey;
	SIZE_T PeakVirtualSize;
	SIZE_T VirtualSize;
	ULONG PageFaultCount;
	SIZE_T PeakWorkingSetSize;
	SIZE_T WorkingSetSize;
	SIZE_T QuotaPeakPagedPoolUsage;
	SIZE_T QuotaPagedPoolUsage;
	SIZE_T QuotaPeakNonPagedPoolUsage;
	SIZE_T QuotaNonPagedPoolUsage;
	SIZE_T PagefileUsage;
	SIZE_T PeakPagefileUsage;
	SIZE_T PrivatePageCount;
	LARGE_INTEGER ReadOperationCount;
	LARGE_INTEGER WriteOperationCount;
	LARGE_INTEGER OtherOperationCount;
	LARGE_INTEGER ReadTransferCount;
	LARGE_INTEGER WriteTransferCount;
	LARGE_INTEGER OtherTransferCount;
	SYSTEM_THREAD_INFORMATION Threads[1];
}SYSTEM_PROCESS_INFO, *PSYSTEM_PROCESS_INFO;

typedef struct _SYSTEM_MODULE
{
	ULONG_PTR Reserved[2];
	PVOID Base;
	ULONG Size;
	ULONG Flags;
	USHORT Index;
	USHORT Unknown;
	USHORT LoadCount;
	USHORT ModuleNameOffset;
	CHAR ImageName[256];
} SYSTEM_MODULE, *PSYSTEM_MODULE;

typedef struct _SYSTEM_MODULE_INFORMATION
{
	ULONG_PTR ulModuleCount;
	SYSTEM_MODULE Modules[1];
} SYSTEM_MODULE_INFORMATION, *PSYSTEM_MODULE_INFORMATION;

typedef struct _LDR_DATA_TABLE_ENTRY32
{
	LIST_ENTRY32 InLoadOrderLinks;
	LIST_ENTRY32 InMemoryOrderLinks;
	LIST_ENTRY32 InInitializationOrderLinks;
	ULONG DllBase;
	ULONG EntryPoint;
	ULONG SizeOfImage;
	UNICODE_STRING32 FullDllName;
	UNICODE_STRING32 BaseDllName;
	ULONG Flags;
	USHORT LoadCount;
	USHORT TlsIndex;
	LIST_ENTRY32 HashLinks;
	ULONG TimeDateStamp;
} LDR_DATA_TABLE_ENTRY32, * PLDR_DATA_TABLE_ENTRY32;

typedef struct _PEB_LDR_DATA32
{
	ULONG Length;
	UCHAR Initialized;
	ULONG SsHandle;
	LIST_ENTRY32 InLoadOrderModuleList;
	LIST_ENTRY32 InMemoryOrderModuleList;
	LIST_ENTRY32 InInitializationOrderModuleList;
} PEB_LDR_DATA32, * PPEB_LDR_DATA32;

typedef struct _PEB32
{
	UCHAR InheritedAddressSpace;
	UCHAR ReadImageFileExecOptions;
	UCHAR BeingDebugged;
	UCHAR BitField;
	ULONG Mutant;
	ULONG ImageBaseAddress;
	ULONG Ldr;
	ULONG ProcessParameters;
	ULONG SubSystemData;
	ULONG ProcessHeap;
	ULONG FastPebLock;
	ULONG AtlThunkSListPtr;
	ULONG IFEOKey;
	ULONG CrossProcessFlags;
	ULONG UserSharedInfoPtr;
	ULONG SystemReserved;
	ULONG AtlThunkSListPtr32;
	ULONG ApiSetMap;
} PEB32, * PPEB32;

typedef struct _SYSTEM_HANDLE
{
	ULONG ProcessId;
	UCHAR ObjectTypeNumber;
	UCHAR Flags;
	USHORT Handle;
	PVOID Object;
	ACCESS_MASK GrantedAccess;
} SYSTEM_HANDLE, * PSYSTEM_HANDLE;

typedef struct _SYSTEM_HANDLE_INFORMATION
{
	ULONG NumberOfHandles;
	SYSTEM_HANDLE Handles[1];
} SYSTEM_HANDLE_INFORMATION, * PSYSTEM_HANDLE_INFORMATION;

typedef struct _OBJECT_TYPE_INFORMATION {
	UNICODE_STRING TypeName;
	ULONG TotalNumberOfObjects;
	ULONG TotalNumberOfHandles;
} OBJECT_TYPE_INFORMATION, * POBJECT_TYPE_INFORMATION;

struct DECLSPEC_ALIGN(16) xmm_
{
	u64 low{};
	i64 high{};
};

class DECLSPEC_ALIGN(16) VM_CONTEXT
{
public:
	u64 rax;
	u64 rcx;
	u64 rdx;
	u64 rbx;
	u64 _;
	u64 rbp;
	u64 rsi;
	u64 rdi;
	u64 r8;
	u64 r9;
	u64 r10;
	u64 r11;
	u64 r12;
	u64 r13;
	u64 r14;
	u64 r15;

	xmm_ xmm0;
	xmm_ xmm1;
	xmm_ xmm2;
	xmm_ xmm3;
	xmm_ xmm4;
	xmm_ xmm5;
	/*xmm_ xmm6;
	xmm_ xmm7;
	xmm_ xmm8;
	xmm_ xmm9;
	xmm_ xmm10;
	xmm_ xmm11;
	xmm_ xmm12;
	xmm_ xmm13;
	xmm_ xmm14;
	xmm_ xmm15;*/

	//        mov r8, [rcx]
    //        movups[r8]VM_CONTEXT.xmm6, xmm6
    //        movups[r8]VM_CONTEXT.xmm7, xmm7
    //        movups[r8]VM_CONTEXT.xmm8, xmm8
    //        movups[r8]VM_CONTEXT.xmm9, xmm9
    //        movups[r8]VM_CONTEXT.xmm10, xmm10
    //        movups[r8]VM_CONTEXT.xmm11, xmm11
    //        movups[r8]VM_CONTEXT.xmm12, xmm12
    //        movups[r8]VM_CONTEXT.xmm13, xmm13
    //        movups[r8]VM_CONTEXT.xmm14, xmm14
    //        movups[r8]VM_CONTEXT.xmm15, xmm15
};

class DECLSPEC_ALIGN(16) VM_CONTEXT_XMM
{
public:
	xmm_ _6;
	xmm_ _7;
	xmm_ _8;
	xmm_ _9;
	xmm_ _10;
	xmm_ _11;
	xmm_ _12;
	xmm_ _13;
	xmm_ _14;
	xmm_ _15;

	naked static void Save(VM_CONTEXT_XMM* Rcx)
	{
		__asm
		{
			movups xmm6, [rcx]VM_CONTEXT_XMM._6
			movups xmm7, [rcx]VM_CONTEXT_XMM._7
			movups xmm8, [rcx]VM_CONTEXT_XMM._8
			movups xmm9, [rcx]VM_CONTEXT_XMM._9
			movups xmm10, [rcx]VM_CONTEXT_XMM._10
			movups xmm11, [rcx]VM_CONTEXT_XMM._11
			movups xmm12, [rcx]VM_CONTEXT_XMM._12
			movups xmm13, [rcx]VM_CONTEXT_XMM._13
			movups xmm14, [rcx]VM_CONTEXT_XMM._14
			movups xmm15, [rcx]VM_CONTEXT_XMM._15
			ret
		}
	}
};

using PVM_CONTEXT = VM_CONTEXT*;
using PVM_CONTEXT_XMM = VM_CONTEXT_XMM*;

enum cpu_flags_enum : int
{
	cpu_flags_carry_flag = 0,
	cpu_flags_parity_flag = 2,
	cpu_flags_auxiliary_carry_flag = 4,
	cpu_flags_zero_flag = 6,
	cpu_flags_sign_flag = 7,
	cpu_flags_trap_flag = 8,
	cpu_flags_interrupt_enable_flag = 9,
	cpu_flags_direction_flag = 10,
	cpu_flags_overflow_flag = 11,
	cpu_flags_privilege_level = 12,
	cpu_flags_privilege_level_2 = 13,
	cpu_flags_nested_task = 14,
	cpu_flags_resume_flag = 16,
	cpu_flags_alignment_check = 18
};

class VM_GUEST_CONTEXT
{
public:
	PVM_CONTEXT vm;
	PVM_CONTEXT_XMM xmm;
	u64 rip = 0;
	u64 rsp = 0;
	u64 r_flags = 0;
	u8 instruction[16]{};

	explicit VM_GUEST_CONTEXT(const PVM_CONTEXT ctx, const PVM_CONTEXT_XMM xmm_ctx) : vm(ctx), xmm(xmm_ctx) {}

    [[nodiscard]] bool test(const int flag) const
    {
		return std::bitset<64>(r_flags).test(flag);
	}

	void set(const int flag, const bool _Val = true)
	{
		r_flags = std::bitset<64>(r_flags).set(flag, _Val).to_ullong();
	}   
};

#define IMAGE_NUMBEROF_DIRECTORY_ENTRIES 16

#define WOW64_SIZE_OF_80387_REGISTERS      80

#define WOW64_MAXIMUM_SUPPORTED_EXTENSION     512

typedef struct _WOW64_FLOATING_SAVE_AREA {
	DWORD   ControlWord;
	DWORD   StatusWord;
	DWORD   TagWord;
	DWORD   ErrorOffset;
	DWORD   ErrorSelector;
	DWORD   DataOffset;
	DWORD   DataSelector;
	BYTE    RegisterArea[WOW64_SIZE_OF_80387_REGISTERS];
	DWORD   Cr0NpxState;
} WOW64_FLOATING_SAVE_AREA;

typedef struct _WOW64_CONTEXT {

	//
	// The flags values within this flag control the contents of
	// a CONTEXT record.
	//
	// If the context record is used as an input parameter, then
	// for each portion of the context record controlled by a flag
	// whose value is set, it is assumed that that portion of the
	// context record contains valid context. If the context record
	// is being used to modify a threads context, then only that
	// portion of the threads context will be modified.
	//
	// If the context record is used as an IN OUT parameter to capture
	// the context of a thread, then only those portions of the thread's
	// context corresponding to set flags will be returned.
	//
	// The context record is never used as an OUT only parameter.
	//

	DWORD ContextFlags;

	//
	// This section is specified/returned if CONTEXT_DEBUG_REGISTERS is
	// set in ContextFlags.  Note that CONTEXT_DEBUG_REGISTERS is NOT
	// included in CONTEXT_FULL.
	//

	DWORD   Dr0;
	DWORD   Dr1;
	DWORD   Dr2;
	DWORD   Dr3;
	DWORD   Dr6;
	DWORD   Dr7;

	//
	// This section is specified/returned if the
	// ContextFlags word contians the flag CONTEXT_FLOATING_POINT.
	//

	WOW64_FLOATING_SAVE_AREA FloatSave;

	//
	// This section is specified/returned if the
	// ContextFlags word contians the flag CONTEXT_SEGMENTS.
	//

	DWORD   SegGs;
	DWORD   SegFs;
	DWORD   SegEs;
	DWORD   SegDs;

	//
	// This section is specified/returned if the
	// ContextFlags word contians the flag CONTEXT_INTEGER.
	//

	DWORD   Edi;
	DWORD   Esi;
	DWORD   Ebx;
	DWORD   Edx;
	DWORD   Ecx;
	DWORD   Eax;

	//
	// This section is specified/returned if the
	// ContextFlags word contians the flag CONTEXT_CONTROL.
	//

	DWORD   Ebp;
	DWORD   Eip;
	DWORD   SegCs;              // MUST BE SANITIZED
	DWORD   EFlags;             // MUST BE SANITIZED
	DWORD   Esp;
	DWORD   SegSs;

	//
	// This section is specified/returned if the ContextFlags word
	// contains the flag CONTEXT_EXTENDED_REGISTERS.
	// The format and contexts are processor specific
	//

	BYTE    ExtendedRegisters[WOW64_MAXIMUM_SUPPORTED_EXTENSION];

} WOW64_CONTEXT;

typedef VOID(NTAPI* PKNORMAL_ROUTINE)(
	PVOID NormalContext,
	PVOID SystemArgument1,
	PVOID SystemArgument2
	);

typedef VOID(NTAPI* PKKERNEL_ROUTINE)(
	PRKAPC Apc,
	PKNORMAL_ROUTINE* NormalRoutine,
	PVOID* NormalContext,
	PVOID* SystemArgument1,
	PVOID* SystemArgument2
	);

typedef enum _KAPC_ENVIRONMENT {
	OriginalApcEnvironment,
	AttachedApcEnvironment,
	CurrentApcEnvironment,
	InsertApcEnvironment
} KAPC_ENVIRONMENT, * PKAPC_ENVIRONMENT;

typedef VOID(NTAPI* PKRUNDOWN_ROUTINE)(PRKAPC Apc);

#define RVA(Instr, InstrSize) (Instr ? ((DWORD64)Instr + InstrSize + *(LONG*)((DWORD64)Instr + (InstrSize - sizeof(LONG)))) : 0)
#define RVA2(Instr, InstrSize, Off) (Instr ? ((DWORD64)Instr + InstrSize + *(LONG*)((DWORD64)Instr + Off)) : 0)

#define IMAGE_DIRECTORY_ENTRY_EXPORT 0
#define IMAGE_NT_OPTIONAL_HDR32_MAGIC 0x10b
#define IMAGE_NT_OPTIONAL_HDR64_MAGIC 0x20b
#define IMAGE_ROM_OPTIONAL_HDR_MAGIC  0x107

#define NT_HEADER(ModBase) (PIMAGE_NT_HEADERS)((ULONG64)(ModBase) + ((PIMAGE_DOS_HEADER)(ModBase))->e_lfanew)
#define NT_HEADER32(ModBase) (PIMAGE_NT_HEADERS32)((ULONG64)(ModBase) + ((PIMAGE_DOS_HEADER)(ModBase))->e_lfanew)

#define SizeAlign(Size) ((Size + 0xFFF) & 0xFFFFFFFFFFFFF000)

extern "C"
{
	NTKERNELAPI NTSTATUS __stdcall ZwQueryInformationProcess(
	HANDLE ProcessHandle,
	PROCESSINFOCLASS ProcessInformationClass,
	PVOID ProcessInformation,
	ULONG ProcessInformationLength);

	NTKERNELAPI NTSTATUS __stdcall ZwSetInformationProcess(
		HANDLE ProcessHandle,
		PROCESSINFOCLASS ProcessInformationClass,
		PVOID ProcessInformation,
		ULONG ProcessInformationLength);

	NTKERNELAPI NTSYSAPI
		NTSTATUS
		NTAPI
		ZwLockVirtualMemory(


			IN HANDLE               ProcessHandle,
			IN PVOID* BaseAddress,
			IN OUT PULONG64           NumberOfBytesToLock,
			IN ULONG                LockOption);

	NTKERNELAPI
		VOID
		NTAPI
		KeInitializeApc(
			IN PKAPC Apc,
			IN PKTHREAD Thread,
			IN KAPC_ENVIRONMENT ApcStateIndex,
			IN PKKERNEL_ROUTINE KernelRoutine,
			IN PKRUNDOWN_ROUTINE RundownRoutine,
			IN PKNORMAL_ROUTINE NormalRoutine,
			IN KPROCESSOR_MODE ApcMode,
			IN PVOID NormalContext
		);

	NTKERNELAPI
		BOOLEAN
		NTAPI
		KeInsertQueueApc(
			PKAPC Apc,
			PVOID SystemArgument1,
			PVOID SystemArgument2,
			KPRIORITY Increment
		);

		NTKERNELAPI NTSYSAPI
		NTSTATUS
		NTAPI
		ZwUnlockVirtualMemory(


			IN HANDLE               ProcessHandle,
			IN PVOID* BaseAddress,
			IN OUT PULONG64           NumberOfBytesToLock,
			IN ULONG                LockOption);

	NTKERNELAPI NTSTATUS NTAPI MmCopyVirtualMemory
	(
		PEPROCESS SourceProcess,
		PVOID SourceAddress,
		PEPROCESS TargetProcess,
		PVOID TargetAddress,
		SIZE_T BufferSize,
		KPROCESSOR_MODE PreviousMode,
		PSIZE_T ReturnSize
	);

	NTKERNELAPI PPEB PsGetProcessPeb(PEPROCESS);
	NTKERNELAPI PVOID PsGetProcessWow64Process(PEPROCESS Process);
	NTKERNELAPI void PsReleaseProcessExitSynchronization(PEPROCESS);
	NTKERNELAPI NTSTATUS PsAcquireProcessExitSynchronization(PEPROCESS);
	NTKERNELAPI NTSTATUS KeUserModeCallback(ULONG, PVOID, ULONG, PVOID, PVOID);
	NTKERNELAPI NTSTATUS ZwWaitForMultipleObjects(
		ULONG Count,
		HANDLE Object[],
		WAIT_TYPE WaitType,
		BOOLEAN Alertable,
		PLARGE_INTEGER Time);
	NTSYSAPI __int64 __fastcall PsGetThreadWin32Thread(PETHREAD a1);
	NTSYSAPI NTSTATUS ZwProtectVirtualMemory(HANDLE, PVOID*, SIZE_T*, ULONG, PULONG);
	NTSYSAPI void RtlRestoreContext(struct _CONTEXT* ContextRecord, struct _EXCEPTION_RECORD* ExceptionRecord);
	NTSYSAPI NTSTATUS RtlCreateUserThread(HANDLE, PVOID, BOOLEAN, ULONG, SIZE_T, SIZE_T, PVOID, PVOID, PHANDLE, PCLIENT_ID);
	NTKERNELAPI
		PVOID
		NTAPI
		PsGetThreadTeb(IN PETHREAD Thread);

	NTKERNELAPI
		PVOID
		NTAPI
		PsGetCurrentProcessWow64Process();

	NTKERNELAPI
		BOOLEAN
		NTAPI
		KeTestAlertThread(IN KPROCESSOR_MODE AlertMode);

	NTKERNELAPI
		PVOID
		NTAPI
		PsGetProcessDxgProcess(PEPROCESS Proc);

	NTKERNELAPI
		CHAR*
		NTAPI
		PsGetProcessImageFileName(PEPROCESS Proc);

	NTKERNELAPI NTSTATUS ObReferenceObjectByName(PUNICODE_STRING ObjectName, ULONG Attributes, PACCESS_STATE AccessState, ACCESS_MASK DesiredAccess, POBJECT_TYPE ObjectType, KPROCESSOR_MODE AccessMode, PVOID ParseContext, PVOID* Object);
}