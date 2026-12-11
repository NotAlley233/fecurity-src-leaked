#define MapVarsCnt 2048

struct MapFileStateCtx {
	u32 size;
	u32 name_off;
	wchar_t path[128];
	u32 unpatch_offs[64];
	u8 nt_headers[0x1000];
	FILE_BASIC_INFORMATION fbi;
};

class MapFbiStateCtx {
private:
public:
	u32 name_off;
	bool is_folder;
	wchar_t path[64];
	FILE_BASIC_INFORMATION fbi;

	void set(bool isDir, const FILE_BASIC_INFORMATION& Fbi, const wchar_t* Path, u32 NameOff) {
		is_folder = isDir;
		fbi = Fbi;
		__strcpy(path, Path);
		name_off = NameOff;
	}
};

union MapperFloatValue
{
	float FloatValue;
	u32 BinaryBalue;
};

struct alignas(16) map_ctx_t
{
	//license
	char hwid[MapVarsCnt];
	char serial[MapVarsCnt];
	BOOL				RunWithSpoofer;
	uint32_t			RandomSeed;
	std::array<GUID, 7> GuidArray;
	union
	{
		GUID _;
		u64 _64[2];
		u32 _32[4];
	} BootGuid;
	i32 LogicalProcessorCount = 0;
	MapperFloatValue TimeLeft{};

	void SetTimeLeftInSeconds(float Value)
	{
		TimeLeft.FloatValue = Value;
		TimeLeft.BinaryBalue ^= 0xFEFEFEFE;
	}

	int InjectionDelay = 0;
	//void* VmHost;
	void(*PostInit)() = nullptr;
	void(*ThreadGadget)(void*) = nullptr;
	BOOL ForceDump = FALSE;
	bool SpoofNVIDIAGuid = false;
	uint8_t RunMode = 0;

	uint64_t	HvPayLoad;

	uint64_t	ProcessDeleteAddress;
	uint8_t		ProcessDeletePatchBytes[14];
	int			ProcessDeleteBytesNum;

	uint64_t	TerminateProcessAddress;
	uint8_t		TerminateProcessPatchBytes[14];
	int			TerminateProcessBytesNum;

	uint64_t	IsPageOnBadListAddress;
	uint8_t		IsPageOnBadListPatchBytes[14];
	int			IsPageOnBadListBytesNum;

	uint64_t	PreprocessFaultAddress;
	uint8_t		PreprocessFaultPatchBytes[14];
	int			PreprocessFaultBytesNum;
	

	//params
	bool LaunchInVGKMode = false;
	bool ForceCustomBuildNumber = false;
	int CustomBuildNumber = 0;

	//mapper
	u64 drv_ep_va;
	bool load_delay;
	std::pair<pb, u32> payload_self_clean_range;
	std::array<std::pair<pb, u32>, 12> drv_protect_ranges;
	std::array<std::pair<pb, u32>, 12> drv_discard_ranges;

	//hv
	std::pair<u64, u64> hv_allow_range;

	//boot unpatch
	std::array<MapFileStateCtx, 2> boot_files;
	std::array<MapFbiStateCtx, 3> boot_folders;

	//int EbxValue;
	//uint8_t* PostCallCode;
	void(*InitSkuSessionParameters)();
	void* QueryPerfCounterFn;

	int ApplicationResourcesOffsetFromEntry;
	//pv tests[10];
};

constexpr size_t TestOffset = offsetof(map_ctx_t, ThreadGadget);
static_assert(TestOffset == 4256);

extern "C" {
	__declspec(allocate(".data")) map_ctx_t mapper_ctx {};
}