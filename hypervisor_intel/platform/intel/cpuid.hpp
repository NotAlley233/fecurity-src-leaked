#pragma once

struct FeatureInformation
{
    // EAX:
    unsigned int Stepping : 4;
    unsigned int Model : 4;
    unsigned int FamilyId : 4;
    unsigned int ProcessorType : 2;
    unsigned int : 2;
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
    unsigned int DTES64 : 1; // 64-bit DS area
    unsigned int MONITOR : 1;
    unsigned int DS_CPL : 1; // CPL qualified debug store
    unsigned int VMX : 1;
    unsigned int SMX : 1;
    unsigned int EIST : 1; // Enhanced Intel Speed-Step
    unsigned int TM2 : 1; // Thermal monitor 2
    unsigned int SSSE3 : 1;
    unsigned int CNXT_ID : 1; // L1 context ID
    unsigned int SDBG : 1; // Support of IA32_DEBUG_INTERFACE MSR
    unsigned int FMA : 1;
    unsigned int CMPXCHG16B : 1;
    unsigned int xTPRUpdateControl : 1; // Support of IA32_MISC_ENABLE changing
    unsigned int PDCM : 1; // Perfmon and debug capability: support of MSR IA32_PERF_CAPABILITIES
    unsigned int : 1;
    unsigned int PCID : 1; // Process-context identifiers: support of setting the CR4.PCIDE to 1
    unsigned int DSA : 1; // Ability to prefetch data from a memory mapped device
    unsigned int SSE41 : 1;
    unsigned int SSE42 : 1;
    unsigned int x2APIC : 1; // Support of x2APIC feature
    unsigned int MOVBE : 1;
    unsigned int POPCNT : 1;
    unsigned int TSCDeadline : 1; // Indicates that the processor's local APIC timer supports one-shot operation using a TSC deadline value
    unsigned int AESNI : 1;
    unsigned int XSAVE : 1;
    unsigned int OSXSAVE : 1;
    unsigned int AVX : 1;
    unsigned int F16C : 1;
    unsigned int RDRAND : 1;
    unsigned int NotUsed : 1; // Always returns 0

    // EDX:
    unsigned int FPU : 1;
    unsigned int VME : 1; // Virtual 8086-mode enhancements (including CR4.VME, CR4.PVI, EFLAGS.VIF and EFLAGS.VIP, etc.)
    unsigned int DE : 1; // Debugging extensions
    unsigned int PSE : 1; // Page size extension
    unsigned int TSC : 1; // Time stamp counter
    unsigned int MSR : 1; // RDMSR/WRMSR support
    unsigned int PAE : 1; // Physical address extensions support
    unsigned int MCE : 1; // Machine check exception
    unsigned int CX8 : 1; // CMPXCHG8B
    unsigned int APIC : 1;
    unsigned int : 1;
    unsigned int SEP : 1; // SYSENTER/SYSEXIT instructions support
    unsigned int MTRR : 1; // Memory-Type Range Registers support
    unsigned int PGE : 1; // Page global bit (CR4.PGE bit controls this feature)
    unsigned int MCA : 1; // Machine check architecture
    unsigned int CMOV : 1; // Conditional move instruction support
    unsigned int PAT : 1; // Page attribute table
    unsigned int PSE36 : 1; // 36-bit page size extension
    unsigned int PSN : 1; // Support of 96-bit processor serial number
    unsigned int CLFSH : 1; // CLFLUSH instruction support
    unsigned int : 1;
    unsigned int DS : 1; // Debug store
    unsigned int ACPI : 1; // Thermal Monitor and Software Controlled Clock Facilities
    unsigned int MMX : 1;
    unsigned int FXSR : 1; // FXSAVE and FXRSTOR support
    unsigned int SSE : 1;
    unsigned int SSE2 : 1;
    unsigned int SS : 1; // Self-snoop
    unsigned int HTT : 1; // Max APIC IDs reserved field is Valid (CPUID.1.EBX.LogicalProcessorCount is valid)
    unsigned int TM : 1; // Thermal monitor
    unsigned int : 1;
    unsigned int PBE : 1; // Pending break enable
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
    unsigned int : 32;

    // ECX:
    unsigned int LahfSahf : 1;
    unsigned int : 4;
    unsigned int LZCNT : 1;
    unsigned int : 2;
    unsigned int PREFETCHW : 1;
    unsigned int : 23;

    // EDX:
    unsigned int : 11;
    unsigned int SysCallSysRet : 1;
    unsigned int : 8;
    unsigned int NX : 1;
    unsigned int : 5;
    unsigned int Page1Gb : 1; // 1-Gb large page support
    unsigned int RdtscpIa32TscAux : 1;
    unsigned int : 1;
    unsigned int IA64 : 1; // Intel64 Architecture support
    unsigned int : 2;
};