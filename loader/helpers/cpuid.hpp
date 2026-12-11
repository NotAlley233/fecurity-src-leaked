#pragma once

namespace CpuId
{
    namespace Intel
    {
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

        FeatureInformation GetFeatureInformation()
        {
            FeatureInformation result;
            __asm
            {
                mov eax, 1
                cpuid
                mov dword ptr[result], eax
                mov dword ptr[result + 4], ebx
                mov dword ptr[result + 8], ecx
                mov dword ptr[result + 12], edx
            }
            return result;
        }

        namespace FeatureSupport
        {
            naked bool AdvancedVectorExtensions()
            {
                __asm {
                    mov eax, 1
                    cpuid
                    and ecx, 018000000H
                    cmp ecx, 018000000H // check both OSXSAVE and AVX feature flags 
                    jne NOT_SUPPORTED
                    xor ecx, ecx
                    xgetbv
                    and eax, 06H
                    cmp eax, 06H
                    jne NOT_SUPPORTED
                    mov al, 1
                    jmp DONE
                    NOT_SUPPORTED :
                    xor al, al
                    DONE :
                    ret;
                }
            }

            naked bool AdvancedVectorExtensions2()
            {
                __asm {
                    mov eax, 1
                    cpuid
                    and ecx, 018000000H
                    cmp ecx, 018000000H // check both OSXSAVE and AVX feature flags 
                    jne NOT_SUPPORTED
                    mov eax, 7
                    mov ecx, 0
                    cpuid
                    bt ebx, 5 //Bit 05: AVX2. Supports Intel® Advanced Vector Extensions 2 (Intel® AVX2) if 1.
                    jnb short NOT_SUPPORTED
                    xor ecx, ecx
                    xgetbv;
                    and eax, 06H
                    cmp eax, 06H
                    jne NOT_SUPPORTED
                    mov al, 1
                    jmp DONE
                    NOT_SUPPORTED :
                    xor al, al
                    DONE :
                    ret;
                }
            }

            inline bool VirtualMachineExtensions()
            {
                int info[4];
                __cpuidex(&info[0], 0x00000001, 0);
                if ((info[2] >> 31) & 1)
                    return true;
                return GetFeatureInformation().VMX;
            }
        }
    }

    namespace Amd
    {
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

        FeatureInformation GetCPUFeatureInformation()
        {
            FeatureInformation result;
            __asm
            {
                mov eax, 1
                cpuid
                mov dword ptr[result], eax
                mov dword ptr[result + 4], ebx
                mov dword ptr[result + 8], ecx
                mov dword ptr[result + 12], edx
            }
            return result;
        }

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

        ExtendedFeatureInformation GetCPUExtendedFeatureInformation()
        {
            ExtendedFeatureInformation result;
            __asm
            {
                mov eax, 0x80000001
                cpuid
                mov dword ptr[result], eax
                mov dword ptr[result + 4], ebx
                mov dword ptr[result + 8], ecx
                mov dword ptr[result + 12], edx
            }
            return result;
        }

        struct SvmFeatures
        {
            unsigned int : 32; // EAX
            unsigned int : 32; // EBX
            unsigned int : 32; // ECX

            // EDX:
            unsigned int NestedPaging : 1;
            unsigned int LbrVirt : 1;
            unsigned int SVML : 1; // SVM Lock
            unsigned int NRIPS : 1; // NRIP Save
            unsigned int TscRateMsr : 1;
            unsigned int VmcbClean : 1;
            unsigned int FlushByAcid : 1;
            unsigned int DecodeAssists : 1;
            unsigned int : 1;
            unsigned int : 1;
            unsigned int PauseFilter : 1; // Pause intercept filter
            unsigned int : 1;
            unsigned int PauseFilterThreshold : 1;
            unsigned int : 19;
        };

        SvmFeatures GetSvmFeatures()
        {
            SvmFeatures result;
            __asm
            {
                mov eax, 0x8000000A
                cpuid
                mov dword ptr[result], eax
                mov dword ptr[result + 4], ebx
                mov dword ptr[result + 8], ecx
                mov dword ptr[result + 12], edx
            }
            return result;
        }

        /*__attribute__((naked)) bool AVX2_Check()
        {
            __asm {
                xor ecx, ecx
                xgetbv;
                and eax, 06H
                    cmp eax, 06H
                    jne NOT_SUPPORTED
                    mov al, 1
                    jmp DONE
                    NOT_SUPPORTED :
                xor al, al
                    DONE :
                ret;
            }
        }*/
    }
}






struct CPUVendor
{
    union
    {
        char _Str[16]{};
        unsigned int Vendor[3];
    } u;
    constexpr CPUVendor() = default;

    bool GenuineIntel()
    {
        return u.Vendor[0] == 0x756e6547 && u.Vendor[1] == 0x49656e69 && u.Vendor[2] == 0x6c65746e;
    }

    bool AuthenticAMD()
    {
        return u.Vendor[0] == 0x68747541 && u.Vendor[1] == 0x69746E65 && u.Vendor[2] == 0x444D4163;
    }
};

CPUVendor GetCPUVendor()
{
    CPUVendor Vendor = {};
    unsigned int _eax;
    __asm
    {
        xor eax, eax
        xor ecx, ecx
        cpuid
        mov _eax, eax
        lea r10, [Vendor]
        mov[r10], ebx
        mov[r10 + 4], edx
        mov[r10 + 8], ecx
    }
    return Vendor;
}

naked bool HviIsAnyHypervisorPresent()
{
    __asm
    {
        xor     ecx, ecx
        mov     r9d, 1
        mov     eax, r9d
        cpuid
        test    ecx, ecx
        jns     return_false
        xor     ecx, ecx
        movzx   r8d, r8b
        mov     eax, 0x40000001
        cpuid
        cmp     eax, 0x766E6258
        cmovnz  r8d, r9d
        mov     al, r8b
        jmp     out
        return_false:
        xor     al, al
        out:
        ret
    }
}

uint8_t HviIsHypervisorVendorMicrosoft()
{
    if (!HviIsAnyHypervisorPresent())
        return 0;

    uint8_t result = 0;
    __asm
    {
        xor ecx, ecx
        mov     eax, 0x40000000
        cpuid
        mov     al, 1
        cmp     ebx, 0x7263694D
        jnz     short out
        add     al, 1
        cmp     ecx, 0x666F736F
        jnz     short out
        add     al, 1
        cmp     edx, 0x76482074
        jnz     short out
        add     al, 1
        out:
        mov result, al
    }
    return result;
}

inline size_t IntelGetProcessorNameLen(char* _String)
{
    size_t n = 0;
    while (*_String++) n++;
    return n;
}


naked bool IntelGetProcessorName(char* Buffer)
{
    __asm
    {
        sub rsp, 8
        mov[rsp], r14
        mov r14, rcx
        mov eax, 0x80000000
        cpuid
        and ecx, 0x80000000
        jne NOT_SUPPORTED

        mov eax, 0x80000002
        cpuid
        mov[r14], eax
        mov[r14 + 4], ebx
        mov[r14 + 8], ecx
        mov[r14 + 0xC], edx

        mov rcx, r14
        call IntelGetProcessorNameLen

        cmp rax, 0
        jz CODE_OUT

        add r14, rax
        mov eax, 0x80000003
        cpuid

        mov[r14], eax
        mov[r14 + 4], ebx
        mov[r14 + 8], ecx
        mov[r14 + 0xC], edx

        mov rcx, r14
        call IntelGetProcessorNameLen
        cmp rax, 0
        jz CODE_OUT

        add r14, rax
        mov eax, 0x80000004
        cpuid
        mov[r14], eax
        mov[r14 + 4], ebx
        mov[r14 + 8], ecx
        mov[r14 + 0xC], edx
        mov al, 1
        jmp CODE_OUT

        NOT_SUPPORTED :
        mov dword ptr[r14], 0x206E776F
            mov dword ptr[r14 + 4], 0x62206E77
            mov dword ptr[r14 + 8], 0x646E6172
            mov byte ptr[r14 + 0xC], 0
            xor al, al

            CODE_OUT :
        mov r14, [rsp]
            add rsp, 8
            ret
    }
}