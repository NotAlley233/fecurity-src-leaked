#pragma once

inline SMBIOS3_TABLE_HEADER OriginalCopy{};
inline SMBIOS3_TABLE_HEADER SpoofedCopy{};

inline shithook BlUtlCopySmBiosTableDetour{};

noinl EFI_STATUS BlUtlCopySmBiosTable_hk(PSMBIOS3_TABLE_HEADER* HeaderCopy)
{
	BlUtlCopySmBiosTableDetour.set_state(false);
	auto Status = BlUtlCopySmBiosTableDetour.call_org(HeaderCopy);
	BlUtlCopySmBiosTableDetour.set_state(true);

	if (Status == 0)
	{
		if (!OriginalCopy.StructureTableAddress)
		{
			SpoofedCopy = OriginalCopy = **HeaderCopy;

			pb StructureTableAddress = reinterpret_cast<pb>(OriginalCopy.StructureTableAddress);

			PreparedTableAddress = OriginalCopy.StructureTableAddress;
			const auto StartPageOffset = PreparedTableAddress & 0xFFF;
			PreparedTableAddress -= StartPageOffset;
			StructureTableAddress -= StartPageOffset;

			auto CalculateMapSize = ROUND_TO_PAGES(OriginalCopy.StructureTableMaximumSize + StartPageOffset);

			BlMmAllocatePhysicalPagesInRange(&SmBiosTableAllocatedPhysical, CalculateMapSize >> 12, 0xE0000011, 0x210000, 0, 0, 0);

			BlMmMapPhysicalAddressEx(&SmBiosTableAllocatedMapped, SmBiosTableAllocatedPhysical, CalculateMapSize, 0, 0);
			BlMmMapPhysicalAddressEx(&StructureTableAddress, StructureTableAddress, CalculateMapSize, 0, 0);

			StructureTableAddress += StartPageOffset;

			SpoofedCopy.StructureTableAddress = reinterpret_cast<ULONGLONG>(StructureTableAddress);
			PreparedPagesCount = PrepareTableHeader(SpoofedCopy);

			SpoofedCopy.StructureTableAddress = reinterpret_cast<ULONGLONG>(&SmBiosTableAllocatedMapped[StartPageOffset]);
			Efi::SpoofSmBios(&SpoofedCopy);
			SpoofedCopy.StructureTableAddress = reinterpret_cast<ULONGLONG>(&SmBiosTableAllocatedPhysical[StartPageOffset]);

			SpoofedCopy.Checksum = 0;
			SpoofedCopy.Checksum = -BlUtlCheckSum(0, reinterpret_cast<pb>(&HeaderCopy), 0x18, 1);

			StructureTableAddress -= StartPageOffset;
			memcpy(SmBiosTableCopy, SmBiosTableAllocatedMapped, CalculateMapSize);
			BlMmUnmapVirtualAddressEx(SmBiosTableAllocatedMapped, CalculateMapSize, 0);
			BlMmUnmapVirtualAddressEx(StructureTableAddress, CalculateMapSize, 0);
		}

		**HeaderCopy = SpoofedCopy;
	}

	return Status;
}

FORCEINLINE void SpoofSmBios(const PLOADER_PARAMETER_BLOCK LoaderBlock)
{
	*LoaderBlock->Extension->SMBiosEPSHeader = OriginalCopy;
	for (int i = 0; i < PreparedPagesCount; i++)
	{
		const auto Offset = PAGE_4KB * i;
		HyperVisorSwapPage(
			PreparedTableAddress + Offset,
			&SmBiosTableCopy[Offset]);
	}
	BlMmFreePhysicalPages(SmBiosTableAllocatedPhysical);
}
