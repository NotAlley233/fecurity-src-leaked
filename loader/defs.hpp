#define FILE_SHARE_VALID_FLAGS          0x00000007

extern "C" {
	typedef enum _SHUTDOWN_ACTION {
		ShutdownNoReboot,
		ShutdownReboot,
		ShutdownPowerOff
	} SHUTDOWN_ACTION, * PSHUTDOWN_ACTION;

	NTSYSCALLAPI VOID RtlGetNtVersionNumbers(DWORD* MajorVersion, DWORD* MinorVersion, DWORD* BuildNumber);
	NTSYSCALLAPI NTSTATUS NTAPI* NtShutdownSystem(IN SHUTDOWN_ACTION Action);
	NTSYSCALLAPI NTSTATUS NtQueryInformationFile(HANDLE, PIO_STATUS_BLOCK, PVOID, ULONG, FILE_INFORMATION_CLASS);
	NTSYSCALLAPI NTSTATUS NtSetInformationFile(HANDLE, PIO_STATUS_BLOCK, PVOID, ULONG, FILE_INFORMATION_CLASS);
	NTSYSCALLAPI NTSTATUS NtWriteFile(
		[in]           HANDLE           FileHandle,
		[in, optional] HANDLE           Event,
		[in, optional] PIO_APC_ROUTINE  ApcRoutine,
		[in, optional] PVOID            ApcContext,
		[out]          PIO_STATUS_BLOCK IoStatusBlock,
		[in]           PVOID            Buffer,
		[in]           ULONG            Length,
		[in, optional] PLARGE_INTEGER   ByteOffset,
		[in, optional] PULONG           Key
	);
}

typedef struct _FILE_BASIC_INFORMATION {
	LARGE_INTEGER CreationTime;
	LARGE_INTEGER LastAccessTime;
	LARGE_INTEGER LastWriteTime;
	LARGE_INTEGER ChangeTime;
	ULONG         FileAttributes;
} FILE_BASIC_INFORMATION, * PFILE_BASIC_INFORMATION;

enum ConsoleColor
{
	Black = 0,
	Blue = 1,
	Green = 2,
	Cyan = 3,
	Red = 4,
	Magenta = 5,
	Brown = 6,
	LightGray = 7,
	DarkGray = 8,
	LightBlue = 9,
	LightGreen = 10,
	LightCyan = 11,
	LightRed = 12,
	LightMagenta = 13,
	Yellow = 14,
	White = 15
};