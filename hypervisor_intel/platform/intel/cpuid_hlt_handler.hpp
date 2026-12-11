#pragma once


#ifdef PROD
#define CPU_ID_GUARD_CALL(...) !HyperVisorProtection || mapper_ctx_hv.login_state ? __VA_ARGS__ : NULL
#else
#define CPU_ID_GUARD_CALL(...) __VA_ARGS__
#endif

//#define MappedHostPhys (pb)(0x7F8000000000)

#include <stl/random.hpp>
#include <stl/cast.hpp>

inline void InitHyperVData()
{
	if (GetDummyPageFrameNumber(0))
		return;

	InitPaging(510);

	//_stosb(DummyPage(0), 0x00, PAGE_4KB);
	auto RandomComponent = Stl::Random(mapper_ctx_hv.RandomSeed);
	for (int J = 0; J < 0x400; ++J)
	{
		reinterpret_cast<uint32_t*>(DummyPage(0))[J] = RandomComponent.NextUInt32();
	}
	GetDummyPageFrameNumber(0) = MiGetPteAddress(DummyPage(0))->pfn;
    /*for (int PageIndex = 0; PageIndex < DummyPagesCount; ++PageIndex)
    {
		RandomComponent.AddSeed(PageIndex);
        for (int J = 0; J < 0x400; ++J)
        {
			reinterpret_cast<volatile uint32_t*>(DummyPage(PageIndex))[J] = RandomComponent.NextUInt32();
        }
		DummyPagePfn[PageIndex] = MiGetPteAddress(DummyPage(PageIndex))->pfn;
    }*/

	/*_stosb(const_cast<pb>(&DummyPage[0]), 0x00, PAGE_4KB);
	DummyPagePfn = MiGetPteAddress(&DummyPage[0])->pfn;*/
	
	uint32_t PhysicalAddressLimit;
	__asm
	{
		mov eax, 0x80000008
		xor ebx, ebx
		cpuid
		and eax, 0xff
		mov PhysicalAddressLimit, eax
	}
	MaximumSupportedPhysicalAddressWidthBit = PhysicalAddressLimit;
	MaximumSupportedPhysicalAddressWidth = (1ui64 << PhysicalAddressLimit) - 1;
}

noinl bool HyperVisorInitialize(FIntelCoreData* CoreState, const PVM_CONTEXT VmContext)
{
	if (VmContext->rax != mapper_ctx_hv.exit_handler_key)
		return false;

	InitHyperVData();

    const auto GuestDirBase = GetGuestCr3();

	for (size_t i = 0; i < 4096; ++i)
	{
		auto AddressOfPage = VmContext->r9 + (i * 0x1000);
		if (auto Data = SplitGuestVirtual(AddressOfPage, GuestDirBase))
		{
			auto [Query, _, GuestPhysical] = Data.value();
			Query.EPTE.PageFrameNumber = GetDummyPageFrameNumber(i % DummyPagesCount);
			UpdateEptEntry(Query.PEPTE, Query.EPTE.Flags, true, true);
		}
	}

	HyperVisorInitState = true;
	ExecuteRange.first = VmContext->r10;
	ExecuteRange.second = VmContext->r11;
	VmContext->rax = mapper_ctx_hv.exit_handler_key ^ VmContext->r9;
	CoreState->SkipInstruction = true;

	return true;
}


#include <crt/spinlock.hpp>

noinl bool SecurityCheck(FIntelCoreData* CoreState, const PVM_CONTEXT VmContext, bool PostCall)
{
	/*mapper_ctx_hv.login_state = TRUE;
	CoreState->SkipInstruction = true;
	return true;*/

	static Atomic::Spinlock SecurityLock;
	SecurityLock.Lock();
	EptLock.Lock();

	if constexpr (debug_level < debug_mode::security)
	{
		trace_fmt("PostCall: %d, LoginState: %d", PostCall, mapper_ctx_hv.login_state);
	}
	
	if (PostCall && !mapper_ctx_hv.login_state)
		return true;

	mapper_ctx_hv.login_state = FALSE;
	if(VmContext->rdx == mapper_ctx_hv.boot_guid._64[0])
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
			EptLock.Unlock();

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
	_vmx_vmwrite(VMCS_GUEST_RSP, CoreState->Rip);
	_vmx_vmwrite(VMCS_GUEST_RFLAGS, 0x100);
	FastKill(0);
#endif

	return true;
}

noinl void DebugMessage(FIntelCoreData* CoreState, const PVM_CONTEXT VmContext)
{
	char LogMessage[256];
	
	if (!read_guest_va_arr(
		GetGuestCr3(), 
		VmContext->rdx, 
		&LogMessage[0],
		static_cast<u32>(VmContext->r8)))
		return;

	LogMessage[VmContext->r8] = '\0';

	LOG("%s", /*VmContext->r8, */LogMessage);
}


//noinl void HvTest(FIntelCoreData* CoreData, const PVM_CONTEXT VmContext, const PVM_CONTEXT_XMM XmmContext)
//{
//	auto GuestCtx = VM_GUEST_CONTEXT(VmContext, XmmContext);
//
//	GuestCtx.rsp = _vmx_vmread(VMCS_GUEST_RSP);
//	GuestCtx.r_flags = _vmx_vmread(VMCS_GUEST_RFLAGS);
//	GuestCtx.rip = CoreData->Rip;
//
//	DbgPrintRegisters(&GuestCtx);
//
//	for (auto It = &VmContext->xmm0; It <= &VmContext->xmm5; It++)
//	{
//		It->low += 1;
//	}
//
//	for (auto It = &XmmContext->_6; It <= &XmmContext->_15; It++)
//	{
//		It->low += 1;
//	}
//}



noinl bool HandleCpuId(FIntelCoreData* CoreState, const PVM_CONTEXT VmContext/*, const PVM_CONTEXT_XMM XmmContext*/)
{
	if (VmContext->rax != mapper_ctx_hv.exit_handler_key) {
		return false;
	}

	if (!IsInAllowedAccessRange<true>(CoreState->Rip)) {
		return false;
	}

	switch (VmContext->rcx)
	{
		case hv_heartbeat_ept:
			{
				EptLock.Lock();
				VmContext->rax = CPU_ID_GUARD_CALL(static_cast<uint64_t>(HeartbeatAll()));
				EptLock.Unlock();
			}
			break;
		case hv_install_ept:
			VmContext->rax = CPU_ID_GUARD_CALL(static_cast<uint64_t>(InstallEptHide(VmContext->rdx & 0xfffffffffffff000)));
			break;
	    case hv_install_ept_new:
			VmContext->rax = CPU_ID_GUARD_CALL(static_cast<uint64_t>(InstallEpt(VmContext, VmContext->rdx)));
			break;
		case hv_install_ept_streaming:
			VmContext->rax = CPU_ID_GUARD_CALL(static_cast<uint64_t>(InstallEptStreaming(VmContext->rdx)));
			break;
	    case hv_swap_page:
			VmContext->rax = SwapPageFrameNumber(VmContext->rdx, VmContext->r8);
			break;
		/*case hv_test:
			HvTest(CoreState, VmContext, XmmContext);
			break;*/
	    case hv_remove_ept:
			VmContext->rax = CPU_ID_GUARD_CALL(RemoveSingleEntry(VmContext->rdx));
			break;
	    case hv_remove_all_ept:
			VmContext->rax = CPU_ID_GUARD_CALL(RemoveAllRemovableEntries());
			break;
		case hv_security:
			return SecurityCheck(CoreState, VmContext, false);
	    case hv_security_post_call:
			return SecurityCheck(CoreState, VmContext, true);
		case hv_read_phys:
			VmContext->rax = static_cast<uint64_t>(HyperVCmdReadPhysicalAddress(VmContext));
			break;
	    case hv_write_phys:
			VmContext->rax = static_cast<uint64_t>(HyperVCmdWritePhysicalAddress(VmContext));
			break;
		case hv_write_virtual:
			VmContext->rax = static_cast<uint64_t>(HyperVCmdWriteVirutalAddress(VmContext));
			break;
		case hv_memset_virtual:
			VmContext->rax = static_cast<uint64_t>(HyperVCmdMemsetVirutalAddress(VmContext));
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
			HyperVGetDebugData(VmContext);
			break;
	    case hv_get_executable_info:
			VmContext->rax = HyperVGetPageInfo(VmContext).Flags;
		    break;
	    case hv_make_executable:
			VmContext->rax = static_cast<uint64_t>(MakeExecutable(VmContext));
		    break;
	    case hv_user_callback_gs_code:
		{
            const auto DirBase = GetGuestCr3();
            const auto GuestGs = _vmx_vmread(VMCS_GUEST_GS);

            const auto RealRdx = read_guest_va<u64>(DirBase, GuestGs + 0x1A8);

			VmContext->rcx = VmContext->rdx;
			VmContext->rdx = RealRdx;
			VmContext->rax = read_guest_va<u64>(DirBase, GuestGs + 8);
			
			write_guest_va(DirBase, VmContext->rax + 4, VmContext->rdx);
			break;
		}

		default:
			return false;
	}
	
	CoreState->SkipInstruction = true;
	return true;
}


