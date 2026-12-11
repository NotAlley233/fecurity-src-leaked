//naked void SelfMemFreeAsm(pv a1, pv a2, pv a3)
//{
//	_asm {
//		sub rsp, 0100h
//		mov rax, rdx
//		mov [rsp], rax
//		mov rax, r8
//		jmp rax
//	}
//}

//noinl void SelfMemFree(pv ptr1, u64 size1)
//{
//	auto ExitThread1 = FindPattern(Kbase2, "E8 ? ? ? ? 33 C9 E8 ? ? ? ? 48 83 C4 58", "PAGE") + 5;
//	//auto ZeroFreeMemory = FindPattern(Kbase2, "40 53 48 83 EC 20 65 48 8B 04 25 ? ? ? ? 48 8B D9 48 C7");
//	
//	//*(pv*)((pb)ptr1 + 0x20) = GetProcAddress(Kbase2, "RtlZeroMemory");
//	//*(pv*)((pb)ptr1 + 0x28) = ptr1;
//	//*(u64*)((pb)ptr1 + 0x30) = size1;
//	
//	SelfMemFreeAsm(ptr1, ExitThread1, ZeroFreeMemory);
//}

naked void SelfMemFreeAsm2(pv ptr, u64 size, pv memzero, pv ext_thread) {
	_asm {
		sub rsp, 0100h
		mov [rsp], r9
		jmp r8
	}
}

noinl void SelfMemCleanup(pv ptr1, u64 size1) {
	auto memzer0 = GetProcAddress(Kbase2, E("RtlZeroMemory"));
	auto ExitThread1 = FindPattern(Kbase2, "E8 ? ? ? ? 33 C9 E8 ? ? ? ? 48 83 C4 58", E("PAGE")) + 5;
	SelfMemFreeAsm2(ptr1, size1, memzer0, ExitThread1);
}