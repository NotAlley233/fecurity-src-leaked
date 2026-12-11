#pragma once

#ifdef PROD
#define CPU_ID_GUARD_CALL(...) !HyperVisorProtection || mapper_ctx_hv.login_state ? __VA_ARGS__ : NULL
#else
#define CPU_ID_GUARD_CALL(...) __VA_ARGS__
#endif

#include "npt/nesting.hpp"
#include "memory/paging.hpp"
#include "handlers/page_swapper.hpp"

#include "platform/amd/npt/entry.hpp"


#include "npt/entry_imp.hpp"

noinl void DebugMessage(const FAmdCoreData* CoreState, const PVM_CONTEXT VmContext)
{
	trace_fmt("Rdx: %p R8: %d", VmContext->rdx, VmContext->r8);

	char LogMessage[256];

	if (!read_guest_va_arr(
		CoreState->Cr3,
		VmContext->rdx,
		&LogMessage[0],
		static_cast<u32>(VmContext->r8)))
		return;

	LogMessage[VmContext->r8] = '\0';

	trace_fmt("%s", LogMessage);
}

noinl bool SecurityCheck(FAmdCoreData* CoreState, const PVM_CONTEXT VmContext, bool PostCall)
{
	/*mapper_ctx_hv.login_state = TRUE;
	CoreState->SkipInstruction = true;
	return true;*/

	static Atomic::Spinlock SecurityLock;
	SecurityLock.Lock();
	NptLock.Lock();

	if constexpr (debug_level < debug_mode::security)
	{
		trace_fmt("PostCall: %d, LoginState: %d", PostCall, mapper_ctx_hv.login_state);
	}

	if (PostCall && !mapper_ctx_hv.login_state)
		return true;

	mapper_ctx_hv.login_state = FALSE;
	if (VmContext->rdx == mapper_ctx_hv.boot_guid._64[0])
	{
		if (VmContext->rbx == mapper_ctx_hv.boot_guid._64[1])
		{
			CoreState->SkipInstruction = true;
			/*VmContext->rax = 0;
			VmContext->rcx = 0;
			VmContext->rdx = 0;
			VmContext->rbx = 0;*/
			mapper_ctx_hv.boot_guid._64[1]++;
			mapper_ctx_hv.login_state = TRUE;

			SecurityLock.Unlock();
			NptLock.Unlock();

			if constexpr (debug_level < debug_mode::security)
			{
				trace_fmt("Exit");
			}

			return true;
		}
	}

#ifndef PROD
	FastKill(1);
#else
	mapper_ctx_hv.login_state = FALSE;
	CoreState->Vmcb()->Rsp() = CoreState->Rip;
	CoreState->Vmcb()->RFlags() = 0x100;
	FastKill(0);
#endif

	return true;
}

noinl bool HandleCpuId(FAmdCoreData* CoreState, const PVM_CONTEXT VmContext, Svm::Vmcb* Vmcb)
{
	if (Vmcb->Rax() != mapper_ctx_hv.exit_handler_key) {
		return false;
	}

	trace_fmt("CommandId: %d Rip: %p", static_cast<int>(VmContext->rcx), CoreState->Rip);

	if (!IsInAllowedAccessRange<true>(CoreState->Rip)) {
		return false;
	}

	switch (VmContext->rcx)
	{
	case hv_heartbeat_ept:
	case hv_install_ept:
		break;
	case hv_install_ept_new:
		Vmcb->Rax() = CPU_ID_GUARD_CALL(static_cast<uint64_t>(InstallNpt(CoreState, Vmcb, VmContext->rdx)));
		break;
	case hv_install_ept_streaming:
	case hv_swap_page:
	case hv_remove_ept:
	case hv_remove_all_ept:
		Vmcb->Rax() = 1;
		//not implemented
		break;
	case hv_security:
		return SecurityCheck(CoreState, VmContext, false);
	case hv_security_post_call:
		return SecurityCheck(CoreState, VmContext, true);
	case hv_read_phys:
		Vmcb->Rax() = static_cast<uint64_t>(HyperVCmdReadPhysicalAddress(VmContext, CoreState->Cr3));
		break;
	case hv_write_phys:
		Vmcb->Rax() = static_cast<uint64_t>(HyperVCmdWritePhysicalAddress(VmContext, CoreState->Cr3));
		break;
	case hv_write_virtual:
		Vmcb->Rax() = static_cast<uint64_t>(HyperVCmdWriteVirutalAddress(VmContext, CoreState->Cr3));
		break;
	case hv_memset_virtual:
		Vmcb->Rax() = static_cast<uint64_t>(HyperVCmdMemsetVirutalAddress(VmContext, CoreState->Cr3));
		break;
	case hv_protect:
		AllowedAccessRange = { VmContext->rdx, VmContext->r8 };
		HyperVisorProtection = AllowedAccessRange.first || AllowedAccessRange.second;
		break;
#ifndef PROD
	case hv_translate_debug_message:
		DebugMessage(CoreState, VmContext);
		break;
	case hv_translate_debug_pointer:
		LOG("%p", VmContext->rdx);
		break;
	case hv_translate_debug_fastkill:
		FastKill(VmContext->rdx);
		break;
#endif
	case hv_get_page_debug_data:
	case hv_get_executable_info:
	case hv_make_executable:
	case hv_user_callback_gs_code:
	case hv_test_1:
	default:
		return false;
	}

	CoreState->SkipInstruction = true;

	return true;
}

#include <stl/random.hpp>

noinl bool HyperVisorInitialize(FAmdCoreData* CoreState, const PVM_CONTEXT VmContext, Svm::Vmcb* Vmcb)
{
	if (Vmcb->Rax() != mapper_ctx_hv.exit_handler_key)
		return false;

	InitPaging(510);

	auto RandomComponent = Stl::Random(mapper_ctx_hv.RandomSeed);
	for (int J = 0; J < 0x400; ++J)
	{
		reinterpret_cast<volatile uint32_t*>(DummyPage(0))[J] = RandomComponent.NextUInt32();
	}
	GetDummyPageFrameNumber(0) = MiGetPteAddress(DummyPage(0))->pfn;

	for (size_t i = 0; i < 4096; ++i)
	{
		auto AddressOfPage = VmContext->r9 + (i * 0x1000);
		if (auto Data = SplitGuestVirtual(CoreState, AddressOfPage))
		{
			auto [Query, _1Gb, _2Mb, GuestPhysical] = Data.value();
			Query.EPTE.pfn = GetDummyPageFrameNumber(i % DummyPagesCount);
			UpdateNptEntry(Query.PEPTE, Query.EPTE.value, true);
		}
	}

	HyperVisorInitState = true;
	ExecuteRange.first = VmContext->r10;
	ExecuteRange.second = VmContext->r11;
	Vmcb->Rax() = mapper_ctx_hv.exit_handler_key ^ VmContext->r9;
	CoreState->SkipInstruction = true;

	return true;
}
