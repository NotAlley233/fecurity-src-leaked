#pragma once 

#include "../shared_data_hv.hpp"

inl bool HyperVisorConnect(int LogicalProcessorsCount, u64 PagesPreAllocated, u64 ExecuteAccessRange, u64 ExecuteAccessRangeEnd)
{
	u64 Result = 0;
	u64 CommandIdentifier = hv_security;
	__asm {
		mov rax, [mapper_ctx_hv]map_ctx_hv_t.exit_handler_key
		mov rcx, CommandIdentifier
		mov r8, LogicalProcessorsCount
		mov r9, PagesPreAllocated
		mov r10, ExecuteAccessRange
		mov r11, ExecuteAccessRangeEnd
		cpuid
		mov Result, rax
	}
	return Result == (mapper_ctx_hv.exit_handler_key ^ PagesPreAllocated);
}

inl void HyperVisorTest(void* RdxShared)
{
	__asm {
		mov rax, [mapper_ctx_hv]map_ctx_hv_t.exit_handler_key
		xor rcx, rcx
		mov rdx, RdxShared
		cpuid
	}
}

inl void HyperVisorProtect(const std::pair<u64, u64>& AllowedVaRange)
{
	u64 allow_rip_start = AllowedVaRange.first;
	u64 allow_rip_end = AllowedVaRange.second;
	__asm {
		mov rax, [mapper_ctx_hv]map_ctx_hv_t.exit_handler_key
		mov rcx, hv_protect
		mov rdx, allow_rip_start
		mov r8, allow_rip_end
		cpuid
	}
}

inl int HyperVisorSwapPage(u64 Destination, pv SourceBuffer)
{
	u64 PageId = 0;
	u64 CommandIdentifier = hv_swap_page;
	__asm {
		mov rax, [mapper_ctx_hv]map_ctx_hv_t.exit_handler_key
		mov rcx, CommandIdentifier
		mov rdx, Destination
		mov r8, SourceBuffer
		cpuid
		mov PageId, rax
	}
	return static_cast<int>(PageId);
}

inl u64 HyperVisorGetHVPageFrameNumber()
{
	u64 Status;
	u64 CommandIdentifier = hv_test_1;
	__asm {
		mov rax, [mapper_ctx_hv]map_ctx_hv_t.exit_handler_key
		mov rcx, CommandIdentifier
		cpuid
		mov Status, rax
	}
	return Status;
}

inl u64 HyperVisorCmdReadPhysical(u64 PhysicalAddress, pv Buffer, size_t BufferSize)
{
	u64 Status;
	u64 CommandIdentifier = hv_read_phys;
	__asm {
		mov rax, [mapper_ctx_hv]map_ctx_hv_t.exit_handler_key
		mov rcx, CommandIdentifier
		mov rdx, PhysicalAddress
		mov r8, Buffer
		mov r9, BufferSize
		cpuid
		mov Status, rax
	}
	return Status;
}

inl u64 HyperVisorCmdWritePhysical(u64 PhysicalAddress, pv Buffer, size_t BufferSize)
{
	u64 Status;
	u64 CommandIdentifier = hv_write_phys;
	__asm {
		mov rax, [mapper_ctx_hv]map_ctx_hv_t.exit_handler_key
		mov rcx, CommandIdentifier
		mov rdx, PhysicalAddress
		mov r8, Buffer
		mov r9, BufferSize
		cpuid
		mov Status, rax
	}
	return Status;
}


inl u64 HyperVisorCmdWriteVirtual(pv VirtualAddress, pv Buffer, size_t BufferSize)
{
	u64 Status;
	u64 CommandIdentifier = hv_write_virtual;
	__asm {
		mov rax, [mapper_ctx_hv]map_ctx_hv_t.exit_handler_key
		mov rcx, CommandIdentifier
		mov rdx, VirtualAddress
		mov r8, Buffer
		mov r9, BufferSize
		cpuid
		mov Status, rax
	}
	return Status;
}

inl void HvMemSet(pv VirtualAddress, int Value, size_t BufferSize)
{
	u64 CommandIdentifier = hv_memset_virtual;
	__asm {
		mov rax, [mapper_ctx_hv]map_ctx_hv_t.exit_handler_key
		mov rcx, CommandIdentifier
		mov rdx, VirtualAddress
		mov r8d, Value
		mov r9, BufferSize
		cpuid
	}
}

inl void HyperVisorDebugMessage(const char* String)
{
	u64 StringLen = __strlen(String);
	u64 CommandIdentifier = hv_translate_debug_message;
	__asm {
		mov r8, StringLen
		mov rax, 0xfacedead11223344
		mov rcx, CommandIdentifier
		mov rdx, String
		cpuid
	}
}

inl HvPageInfo_t HyperVisorGetPageInfo(const void* Address)
{
	u64 Result;
	u64 CommandIdentifier = hv_get_executable_info;
	__asm {
		mov rax, 0xfacedead11223344
		mov rcx, CommandIdentifier
		mov rdx, Address
		cpuid
		mov Result, rax
	}
	return HvPageInfo_t{ .Flags = Result };
}

inl void HyperVisorMakeExecutable(const void* Address)
{
	u64 CommandIdentifier = hv_make_executable;
	__asm {
		mov rax, 0xfacedead11223344
		mov rcx, CommandIdentifier
		mov rdx, Address
		cpuid
	}
}

inl void HyperVisorDebugMessagePtr(void* Value)
{
	u64 CommandIdentifier = hv_translate_debug_pointer;
	__asm {
		mov rax, 0xfacedead11223344
		mov rcx, CommandIdentifier
		mov rdx, Value
		cpuid
	}
}

inl void HyperVisorFastKill(u64 Key)
{
	u64 CommandIdentifier = hv_translate_debug_fastkill;
	__asm {
		mov rax, [mapper_ctx_hv]map_ctx_hv_t.exit_handler_key
		mov rcx, CommandIdentifier
		mov rdx, Key
		cpuid
	}
}

inl void HyperVisorHidePage(u64 VirtualAddress)
{
	u64 CommandIdentifier = hv_install_ept;

	u64 ret;
	__asm {
		mov rax, [mapper_ctx_hv]map_ctx_hv_t.exit_handler_key
		mov rcx, CommandIdentifier
		mov rdx, VirtualAddress
		cpuid
	}
}

//inl void HyperVisorInitPhysicalCluster(u64 VirtualAddress)
//{
//	u64 CommandIdentifier = hv_install_cluster;
//	u64 ret;
//	__asm {
//		mov rax, [mapper_ctx_hv]map_ctx_hv_t.exit_handler_key
//		mov rcx, CommandIdentifier
//		mov rdx, VirtualAddress
//		cpuid
//	}
//}

inl u64 hv_delete_all_ept()
{
	u64 cmd_id = hv_remove_all_ept;
	auto hv_key = mapper_ctx_hv.exit_handler_key;

	u64 ret;
	__asm {
		mov rax, hv_key
		mov rcx, cmd_id
		cpuid
		mov ret, rax
	}

	return ret;
}