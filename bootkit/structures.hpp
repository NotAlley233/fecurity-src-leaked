#pragma once

struct _I386_LOADER_BLOCK
{
	void* CommonDataArea;                                                   //0x0
	ULONG MachineType;                                                      //0x8
	ULONG VirtualBias;                                                      //0xc
};

struct _ARM_LOADER_BLOCK
{
	ULONG PlaceHolder;                                                      //0x0
};

typedef struct _VIRTUAL_EFI_RUNTIME_SERVICES
{
	ULONGLONG GetTime;                                                      //0x0
	ULONGLONG SetTime;                                                      //0x8
	ULONGLONG GetWakeupTime;                                                //0x10
	ULONGLONG SetWakeupTime;                                                //0x18
	ULONGLONG SetVirtualAddressMap;                                         //0x20
	ULONGLONG ConvertPointer;                                               //0x28
	ULONGLONG GetVariable;                                                  //0x30
	ULONGLONG GetNextVariableName;                                          //0x38
	ULONGLONG SetVariable;                                                  //0x40
	ULONGLONG GetNextHighMonotonicCount;                                    //0x48
	ULONGLONG ResetSystem;                                                  //0x50
	ULONGLONG UpdateCapsule;                                                //0x58
	ULONGLONG QueryCapsuleCapabilities;                                     //0x60
	ULONGLONG QueryVariableInfo;                                            //0x68
} VIRTUAL_EFI_RUNTIME_SERVICES, *PVIRTUAL_EFI_RUNTIME_SERVICES;

struct _EFI_FIRMWARE_INFORMATION
{
	ULONG FirmwareVersion;                                                  //0x0
	_VIRTUAL_EFI_RUNTIME_SERVICES* VirtualEfiRuntimeServices;        //0x8
	LONG SetVirtualAddressMapStatus;                                        //0x10
	ULONG MissedMappingsCount;                                              //0x14
	_LIST_ENTRY FirmwareResourceList;                                //0x18
	VOID* EfiMemoryMap;                                                     //0x28
	ULONG EfiMemoryMapSize;                                                 //0x30
	ULONG EfiMemoryMapDescriptorSize;                                       //0x34
};

struct _PCAT_FIRMWARE_INFORMATION
{
	ULONG PlaceHolder;                                                      //0x0
};

struct _FIRMWARE_INFORMATION_LOADER_BLOCK
{
	ULONG FirmwareTypeUefi : 1;                                               //0x0
	ULONG EfiRuntimeUseIum : 1;                                               //0x0
	ULONG EfiRuntimePageProtectionSupported : 1;                              //0x0
	ULONG Reserved : 29;                                                      //0x0
	union
	{
		struct _EFI_FIRMWARE_INFORMATION EfiInformation;                    //0x8
		struct _PCAT_FIRMWARE_INFORMATION PcatInformation;                  //0x8
	} u;                                                                    //0x8
};

typedef struct _LOADER_PARAMETER_BLOCK
{
	ULONG OsMajorVersion;                                                   //0x0
	ULONG OsMinorVersion;                                                   //0x4
	ULONG Size;                                                             //0x8
	ULONG OsLoaderSecurityVersion;                                          //0xc
	struct _LIST_ENTRY LoadOrderListHead;                                   //0x10
	struct _LIST_ENTRY MemoryDescriptorListHead;                            //0x20
	struct _LIST_ENTRY BootDriverListHead;                                  //0x30
	struct _LIST_ENTRY EarlyLaunchListHead;                                 //0x40
	struct _LIST_ENTRY CoreDriverListHead;                                  //0x50
	struct _LIST_ENTRY CoreExtensionsDriverListHead;                        //0x60
	struct _LIST_ENTRY TpmCoreDriverListHead;                               //0x70
	ULONGLONG KernelStack;                                                  //0x80
	ULONGLONG Prcb;                                                         //0x88
	ULONGLONG Process;                                                      //0x90
	ULONGLONG Thread;                                                       //0x98
	ULONG KernelStackSize;                                                  //0xa0
	ULONG RegistryLength;                                                   //0xa4
	VOID* RegistryBase;                                                     //0xa8
	struct _CONFIGURATION_COMPONENT_DATA* ConfigurationRoot;                //0xb0
	CHAR* ArcBootDeviceName;                                                //0xb8
	CHAR* ArcHalDeviceName;                                                 //0xc0
	CHAR* NtBootPathName;                                                   //0xc8
	CHAR* NtHalPathName;                                                    //0xd0
	CHAR* LoadOptions;                                                      //0xd8
	struct _NLS_DATA_BLOCK* NlsData;                                        //0xe0
	struct _ARC_DISK_INFORMATION* ArcDiskInformation;                       //0xe8
	struct _LOADER_PARAMETER_EXTENSION* Extension;                          //0xf0
	union
	{
		struct _I386_LOADER_BLOCK I386;                                     //0xf8
		struct _ARM_LOADER_BLOCK Arm;                                       //0xf8
	} u;                                                                    //0xf8
	struct _FIRMWARE_INFORMATION_LOADER_BLOCK FirmwareInformation;          //0x108
	CHAR* OsBootstatPathName;                                               //0x148
	CHAR* ArcOSDataDeviceName;                                              //0x150
	CHAR* ArcWindowsSysPartName;                                            //0x158
} LOADER_PARAMETER_BLOCK, *PLOADER_PARAMETER_BLOCK;

struct _LOADER_PERFORMANCE_DATA
{
	ULONGLONG StartTime;                                                    //0x0
	ULONGLONG EndTime;                                                      //0x8
	ULONGLONG PreloadEndTime;                                               //0x10
	ULONGLONG TcbLoaderStartTime;                                           //0x18
	ULONGLONG LoadHypervisorTime;                                           //0x20
	ULONGLONG LaunchHypervisorTime;                                         //0x28
	ULONGLONG LoadVsmTime;                                                  //0x30
	ULONGLONG LaunchVsmTime;                                                //0x38
	ULONGLONG ExecuteTransitionStartTime;                                   //0x40
	ULONGLONG ExecuteTransitionEndTime;                                     //0x48
	ULONGLONG LoadDriversTime;                                              //0x50
	ULONGLONG CleanupVsmTime;                                               //0x58
};

struct _PROFILE_PARAMETER_BLOCK
{
	USHORT Status;                                                          //0x0
	USHORT Reserved;                                                        //0x2
	USHORT DockingState;                                                    //0x4
	USHORT Capabilities;                                                    //0x6
	ULONG DockID;                                                           //0x8
	ULONG SerialNumber;                                                     //0xc
};

struct _HEADLESS_LOADER_BLOCK
{
	UCHAR UsedBiosSettings;                                                 //0x0
	UCHAR DataBits;                                                         //0x1
	UCHAR StopBits;                                                         //0x2
	UCHAR Parity;                                                           //0x3
	ULONG BaudRate;                                                         //0x4
	ULONG PortNumber;                                                       //0x8
	UCHAR* PortAddress;                                                     //0x10
	USHORT PciDeviceId;                                                     //0x18
	USHORT PciVendorId;                                                     //0x1a
	UCHAR PciBusNumber;                                                     //0x1c
	USHORT PciBusSegment;                                                   //0x1e
	UCHAR PciSlotNumber;                                                    //0x20
	UCHAR PciFunctionNumber;                                                //0x21
	ULONG PciFlags;                                                         //0x24
	struct _GUID SystemGUID;                                                //0x28
	UCHAR IsMMIODevice;                                                     //0x38
	UCHAR TerminalType;                                                     //0x39
	UCHAR InterfaceType;                                                    //0x3a
	UCHAR RegisterBitWidth;                                                 //0x3b
	UCHAR RegisterAccessSize;                                               //0x3c
};

typedef struct _SMBIOS3_TABLE_HEADER
{
	UCHAR Signature[5];                                                     //0x0
	UCHAR Checksum;                                                         //0x5
	UCHAR Length;                                                           //0x6
	UCHAR MajorVersion;                                                     //0x7
	UCHAR MinorVersion;                                                     //0x8
	UCHAR Docrev;                                                           //0x9
	UCHAR EntryPointRevision;                                               //0xa
	UCHAR Reserved;                                                         //0xb
	ULONG StructureTableMaximumSize;                                        //0xc
	ULONGLONG StructureTableAddress;                                        //0x10
} SMBIOS3_TABLE_HEADER, *PSMBIOS3_TABLE_HEADER;

struct _LOADER_PARAMETER_EXTENSION
{
	ULONG Size;                                                             //0x0
	_PROFILE_PARAMETER_BLOCK Profile;										//0x4
	VOID* EmInfFileImage;                                                   //0x18
	ULONG EmInfFileSize;                                                    //0x20
	VOID* TriageDumpBlock;                                                  //0x28
	struct _HEADLESS_LOADER_BLOCK* HeadlessLoaderBlock;                     //0x30
	_SMBIOS3_TABLE_HEADER* SMBiosEPSHeader;									//0x38
	VOID* DrvDBImage;                                                       //0x40
	ULONG DrvDBSize;                                                        //0x48
	VOID* DrvDBPatchImage;                                                  //0x50
	ULONG DrvDBPatchSize;                                                   //0x58
	struct _NETWORK_LOADER_BLOCK* NetworkLoaderBlock;                       //0x60
	_LIST_ENTRY FirmwareDescriptorListHead;									//0x68
	VOID* AcpiTable;                                                        //0x78
	ULONG AcpiTableSize;                                                    //0x80
	ULONG LastBootSucceeded : 1;                                              //0x84
	ULONG LastBootShutdown : 1;                                               //0x84
	ULONG IoPortAccessSupported : 1;                                          //0x84
	ULONG BootDebuggerActive : 1;                                             //0x84
	ULONG StrongCodeGuarantees : 1;                                           //0x84
	ULONG HardStrongCodeGuarantees : 1;                                       //0x84
	ULONG SidSharingDisabled : 1;                                             //0x84
	ULONG TpmInitialized : 1;                                                 //0x84
	ULONG VsmConfigured : 1;                                                  //0x84
	ULONG IumEnabled : 1;                                                     //0x84
	ULONG IsSmbboot : 1;                                                      //0x84
	ULONG BootLogEnabled : 1;                                                 //0x84
	ULONG DriverVerifierEnabled : 1;                                          //0x84
	ULONG SuppressMonitorX : 1;                                               //0x84
	ULONG KernelCetEnabled : 1;                                               //0x84
	ULONG SuppressSmap : 1;                                                   //0x84
	ULONG Unused : 5;                                                         //0x84
	ULONG FeatureSimulations : 6;                                             //0x84
	ULONG MicrocodeSelfHosting : 1;                                           //0x84
	ULONG XhciLegacyHandoffSkip : 1;                                          //0x84
	ULONG DisableInsiderOptInHVCI : 1;                                        //0x84
	ULONG MicrocodeMinVerSupported : 1;                                       //0x84
	ULONG GpuIommuEnabled : 1;                                                //0x84
	_LOADER_PERFORMANCE_DATA LoaderPerformanceData;                  //0x88
	_LIST_ENTRY BootApplicationPersistentData;                       //0xe8
	VOID* WmdTestResult;                                                    //0xf8
	GUID BootIdentifier;                                            //0x100
	void* Pad[2];
	void* BgContext;
};