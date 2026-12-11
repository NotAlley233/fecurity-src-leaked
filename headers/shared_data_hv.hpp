#pragma once

constexpr u64 mapped_host_phys_pml = 255;
constexpr int mapped_host_phys_gb = 128;

//struct alignas(16) sect_chunk
//{
//	u64 rva;
//	u32 size;
//};

struct alignas(16) map_ctx_hv_t {
	union
	{
		void(*IntelHandler)(pv, pv);
		u64(*AmdHandler)(pv, pv, pv);
		u64 Handler;
	} OriginalHandler;

	union
	{
		void(*IntelHandler)(pv, pv);
		u64 Handler;
	} Handler2;

	//union
	//{
	//	void(*IntelHandler)(pv, pv);
	//	u64 Handler;
	//} Handler3;


	//u64 exit_handler_off;
	u64 exit_handler_key;
	//sect_chunk sects[8];
	u32(*VCpuRequest)(u64, u64*);
	//u64 get_cpu_core_id_off;
	union
	{
		GUID _;
		u64 _64[2];
		u32 _32[4];
	} boot_guid;
	BOOL login_state;

	u8 GetVmcbShellCode[32];
	/*u64 OffsetVmcbBase;
	u64 OffsetVmcb;
	u64 OffsetVmcbLink;*/

	std::pair<u64, u32> hv_base_mod;
	std::pair<u64, u32> ntos_base_mod;
	std::pair<u64, u32> hv_payload_mod;
	u64 hv_payload_mod_def_base;

	uint32_t RandomSeed;
};

enum hv_commands : u64 {
	hv_heartbeat_ept,
	hv_remove_ept,
	hv_install_ept,
	hv_install_ept_new,
	hv_install_ept_streaming,
	hv_remove_all_ept,
	hv_security,
	hv_security_post_call,
	hv_heart_bit,
	hv_ept_diagnostic_single,
	hv_ept_diagnostic_all,
	hv_read_phys,
	hv_write_phys,
	hv_write_virtual,
	hv_memset_virtual,
	hv_swap_page,
	hv_protect,
	hv_translate_debug_message,
	hv_translate_debug_pointer,
	hv_translate_debug_fastkill,
	hv_get_page_debug_data,
	hv_get_executable_info,
	hv_make_executable,
	hv_user_callback_gs_code,
	hv_test_1,
	hv_gpa_2_gva
};


typedef union
{
	struct
	{
		unsigned long long ReadAccess : 1;
		unsigned long long WriteAccess : 1;
		unsigned long long ExecuteAccess : 1;
		unsigned long long UserModeExecuteAccess : 1; // Ignored if "mode-based execute control for EPT" VM-execution control is 0
		unsigned long long Type : 2;
		unsigned long long PageFrameNumber : 58;
	};
	UINT64 Flags;
} HvPageInfo_t;

extern "C" {
	__declspec(allocate(".data")) map_ctx_hv_t mapper_ctx_hv {};
}