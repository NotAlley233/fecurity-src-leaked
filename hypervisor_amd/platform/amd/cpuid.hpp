#pragma once

struct FeatureInformation
{
    // EAX:
    unsigned int Stepping : 4;
    unsigned int Model : 4;
    unsigned int FamilyId : 4;
    unsigned int : 4;
    unsigned int ExtendedModelId : 4;
    unsigned int ExtendedFamilyId : 8;
    unsigned int : 4;

    // EBX:
    unsigned int BrandIndex : 8;
    unsigned int ClflushLineSize : 8; // Value * 8 = cache line size in bytes
    unsigned int LogicalProcessorCount : 8; // Valid only if CPUID.1.EDX.HTT == 1
    unsigned int InitialApicId : 8;

    // ECX:
    unsigned int SSE3 : 1;
    unsigned int PCLMULQDQ : 1;
    unsigned int : 1;
    unsigned int MONITOR : 1;
    unsigned int : 5;
    unsigned int SSSE3 : 1;
    unsigned int : 2;
    unsigned int FMA : 1;
    unsigned int CMPXCHG16B : 1;
    unsigned int : 5;
    unsigned int SSE41 : 1;
    unsigned int SSE42 : 1;
    unsigned int : 1;
    unsigned int MOVBE : 1;
    unsigned int POPCNT : 1;
    unsigned int : 1;
    unsigned int AES : 1;
    unsigned int XSAVE : 1;
    unsigned int OSXSAVE : 1;
    unsigned int AVX : 1;
    unsigned int F16C : 1;
    unsigned int RDRAND : 1;
    unsigned int ReservedForHvGuestStatus : 1; // Reserved for use by hypervisor to indicate guest status

    // EDX:
    unsigned int FPU : 1;
    unsigned int VME : 1; // Virtual 8086-mode enhancements (including CR4.VME, CR4.PVI, EFLAGS.VIF and EFLAGS.VIP, etc.)
    unsigned int DE : 1; // Debugging extensions
    unsigned int PSE : 1; // Page size extension
    unsigned int TSC : 1; // Time stamp counter
    unsigned int MSR : 1; // RDMSR/WRMSR support
    unsigned int PAE : 1; // Physical address extensions support
    unsigned int MCE : 1; // Machine check exception
    unsigned int CMPXCHG8B : 1;
    unsigned int APIC : 1;
    unsigned int : 1;
    unsigned int SysEnterSysExit : 1; // SYSENTER/SYSEXIT instructions support
    unsigned int MTRR : 1; // Memory-Type Range Registers support
    unsigned int PGE : 1; // Page global bit (CR4.PGE bit controls this feature)
    unsigned int MCA : 1; // Machine check architecture
    unsigned int CMOV : 1; // Conditional move instruction support
    unsigned int PAT : 1; // Page attribute table
    unsigned int PSE36 : 1; // 36-bit page size extension
    unsigned int : 1;
    unsigned int CLFSH : 1; // CLFLUSH instruction support
    unsigned int : 3;
    unsigned int MMX : 1;
    unsigned int FXSR : 1; // FXSAVE and FXRSTOR support
    unsigned int SSE : 1;
    unsigned int SSE2 : 1;
    unsigned int : 1;
    unsigned int HTT : 1; // Max APIC IDs reserved field is Valid (CPUID.1.EBX.LogicalProcessorCount is valid)
    unsigned int : 3;
};

struct ExtendedFeatureInformation
{
    // EAX:
    unsigned int Stepping : 4;
    unsigned int Model : 4;
    unsigned int FamilyId : 4;
    unsigned int : 4;
    unsigned int ExtendedModelId : 4;
    unsigned int ExtendedFamilyId : 8;
    unsigned int : 4;

    // EBX:
    unsigned int BrandId : 16;
    unsigned int : 12;
    unsigned int PkgType : 4;

    // ECX:
    unsigned int LahfSahf : 1;
    unsigned int CmpLegacy : 1; // Core multiprocessing legacy mode
    unsigned int SVM : 1; // Secure virtual machine
    unsigned int ExtApicSpace : 1;
    unsigned int AltMovCr8 : 1; // "lock mov cr0" means "mov cr8"
    unsigned int ABM : 1; // Advanced bit manipulation
    unsigned int SSE4A : 1; // EXTRQ, INSERTQ, MOVNTSS, and MOVNTSD instruction support
    unsigned int MisAlignSse : 1; // Misaligned SSE mode
    unsigned int _3DNowPrefetch : 1; // PREFETCH and PREFETCHW instruction support
    unsigned int OSVW : 1; // OS visible workaround
    unsigned int IBS : 1; // Instruction based sampling
    unsigned int XOP : 1; // Extended operation support
    unsigned int SKINIT : 1; // SKINIT and STGI are supported, independent of the value of MSRC000_0080[SVME]
    unsigned int WDT : 1; // Watchdog time support
    unsigned int : 1;
    unsigned int LWP : 1; // Lightweight profiling support
    unsigned int FMA4 : 1;
    unsigned int : 1;
    unsigned int : 1;
    unsigned int NodeId : 1;
    unsigned int : 1;
    unsigned int TBM : 1; // Trailing bit manipulation instruction support
    unsigned int TopologyExtension : 1;
    unsigned int : 9;

    // EDX:
    unsigned int FPU : 1;
    unsigned int VME : 1; // Virtual 8086-mode enhancements (including CR4.VME, CR4.PVI, EFLAGS.VIF and EFLAGS.VIP, etc.)
    unsigned int DE : 1; // Debugging extensions
    unsigned int PSE : 1; // Page size extension
    unsigned int TSC : 1; // Time stamp counter
    unsigned int MSR : 1; // RDMSR/WRMSR support
    unsigned int PAE : 1; // Physical address extensions support
    unsigned int MCE : 1; // Machine check exception
    unsigned int CMPXCHG8B : 1;
    unsigned int APIC : 1;
    unsigned int : 1;
    unsigned int SysCallSysRet : 1; // SYSCALL/SYSRET instructions support
    unsigned int MTRR : 1; // Memory-Type Range Registers support
    unsigned int PGE : 1; // Page global bit (CR4.PGE bit controls this feature)
    unsigned int MCA : 1; // Machine check architecture
    unsigned int CMOV : 1; // Conditional move instruction support
    unsigned int PAT : 1; // Page attribute table
    unsigned int PSE36 : 1; // 36-bit page size extension
    unsigned int : 2;
    unsigned int NX : 1; // No-execute page protection
    unsigned int : 1;
    unsigned int MmxExt : 1;
    unsigned int MMX : 1;
    unsigned int FXSR : 1; // FXSAVE and FXRSTOR support
    unsigned int FFXSR : 1;  // FXSAVE and FXRSTOR instruction optimizations
    unsigned int Page1Gb : 1; // 1-Gb large page support
    unsigned int RDTSCP : 1;
    unsigned int : 1;
    unsigned int LM : 1; // Long-mode
    unsigned int _3DNowExt : 1;
    unsigned int _3DNow : 1;
};