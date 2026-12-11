
//EXTERN_C NTKERNELAPI NTSTATUS ZwLockVirtualMemory(HANDLE ProcessHandle, PVOID* BaseAddress, PULONG64 NumberOfBytesToLock, ULONG LockOption);
//EXTERN_C NTKERNELAPI NTSTATUS ZwUnlockVirtualMemory(HANDLE ProcessHandle, PVOID* BaseAddress, PULONG64 NumberOfBytesToLock, ULONG LockOption);

//Setup Import Defines
#define ImpSet(a) a##Fn = (a##Def)EPtr(GetProcAddress(Kbase2, E(#a)));
#define ImpDef(a) using a##Def = decltype(&a); a##Def a##Fn = nullptr;
#define ImpCall(a, ...) ((a##Def)EPtr(a##Fn))(__VA_ARGS__)

///using gg = decltype(ExAllocatePoolWithTagPriority);

ImpDef(KeQueryPerformanceCounter);

ImpDef(ZwReadFile);
ImpDef(ZwWriteFile);
ImpDef(memset);
ImpDef(memcpy);
ImpDef(ZwProtectVirtualMemory);
ImpDef(PsGetProcessWow64Process);
ImpDef(KeRegisterBoundCallback);
ImpDef(KeDeregisterBoundCallback);
ImpDef(ZwQueryObject);
ImpDef(ExAllocatePoolWithTag);
ImpDef(ExFreePoolWithTag);
ImpDef(IoGetCurrentProcess);
ImpDef(KeAttachProcess);
ImpDef(KeDelayExecutionThread);
ImpDef(KeDetachProcess);
ImpDef(KeEnterGuardedRegion);
ImpDef(KeLeaveGuardedRegion);
ImpDef(KeQueryAuxiliaryCounterFrequency);
ImpDef(KeUserModeCallback);
ImpDef(MmIsAddressValid);
ImpDef(ObfDereferenceObject);
ImpDef(PsAcquireProcessExitSynchronization);
ImpDef(PsGetProcessPeb);
ImpDef(PsLookupProcessByProcessId);
ImpDef(PsLookupThreadByThreadId);
ImpDef(PsReleaseProcessExitSynchronization);
ImpDef(RtlCreateUserThread);
ImpDef(ZwAllocateVirtualMemory);
ImpDef(ZwClose);
ImpDef(ZwFreeVirtualMemory);
ImpDef(ZwQuerySystemInformation);
ImpDef(ZwQueryVirtualMemory); 
ImpDef(MmGetVirtualForPhysical);
ImpDef(PsCreateSystemThread);
ImpDef(PsGetCurrentThreadId);
ImpDef(IoAllocateMdl);
ImpDef(MmBuildMdlForNonPagedPool);
ImpDef(MmMapLockedPages);
ImpDef(MmUnmapLockedPages);
ImpDef(IoFreeMdl);
ImpDef(sprintf);
ImpDef(ObReferenceObjectByName);
ImpDef(PsTerminateSystemThread);
ImpDef(ZwCreateFile);
ImpDef(ZwSetInformationFile);
ImpDef(KeSetSystemAffinityThreadEx);

ImpDef(MmProbeAndLockPages);
ImpDef(MmProbeAndLockSelectedPages);
ImpDef(MmUnlockPages);

ImpDef(MmGetPhysicalAddress);
ImpDef(MmRemovePhysicalMemory);
ImpDef(KeInvalidateAllCaches);