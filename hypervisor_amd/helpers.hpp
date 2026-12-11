#pragma once


inl u32 GetCurrentCoreId() {
	u64 Result;
	return mapper_ctx_hv.VCpuRequest(0x90003ui64, &Result);
}

inl void FastKill([[maybe_unused]] u64 Key = 0)
{
	_asm {
		mov rbx, Key
		ud2
		mov rax, 0
		mov qword ptr [rax], 1
		int 3
	}
}