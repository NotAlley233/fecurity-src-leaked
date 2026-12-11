enum class EPurposePage
{
    //native_emu,
    Temp1,
    Temp2,
    /*map_phys,
    map_phys_1,*/
    NumberOfPages,
};

//const auto MappedHostPhys = (pb)(0x7F8000000000); //pml4 255
//const auto MappedHostPhysEnd = MappedHostPhys + (mapped_host_phys_gb * PAGE_1GB); //pml4 255

constexpr_addr(pb, MappedHostPhys, (mapped_host_phys_pml << PXI_SHIFT));
constexpr_addr(u64, MappedHostPhysAsU64, (mapped_host_phys_pml << PXI_SHIFT));
constexpr_addr(pb, MappedHostPhysEnd, MappedHostPhys + (mapped_host_phys_gb * PAGE_1GB))

class FIntelCoreData
{
public:
    PVM_CONTEXT GuestContext = nullptr;

    u64 Rip = 0;
    u64 RipInstructionLength = 0;

    class EptHookEntryBase* CurrentEptEntry = nullptr;
    
    bool SelfMode = false;
    bool WriteMode = false;
    bool SkipInstruction = false;
    bool MonitorTrapFlag = false;

    u64 InterruptibilityState = 0;

    constexpr FIntelCoreData() = default;

    uint8_t NativeEmulatorInstruction[24]{};
};

constexpr int NumCoresMax = 32;

#pragma clang section bss=".pad"

inline FIntelCoreData CoresData[NumCoresMax] = {};

#pragma clang section bss=""

inline FIntelCoreData* GetCoreData()
{
    return &CoresData[GetCurrentCoreId()];
}