#pragma once

#include "smbios.hpp"
#include <stl/random.hpp>

//#define __INTRIN_H
//#include <stl/fixed_queue.hpp>

#define PE_Utils_ToLower(Char) ((Char >= 'A' && Char <= 'Z') ? (Char + 32) : Char)
#define PE_Utils_ToLowerW(Char) ((Char >= L'A' && Char <= L'Z') ? (Char + 32) : Char)

namespace Efi
{
    inline Stl::Random LocalRandomComponent{};
    inline uint32_t LocalRandomSeed{};

    class RandomSeedReset
    {
        Stl::Random* Component_;
        Stl::Random Value;
    public:
        RandomSeedReset() = delete;
        RandomSeedReset(Stl::Random* Component) : Component_(Component)
        {
            Value = *Component;
        }
        ~RandomSeedReset()
        {
            *Component_ = Value;
        }
    };

    template<class SymbolT = char>
    int InlToLower(SymbolT SymbolChar)
    {
        const auto Char = (int)SymbolChar;
        return (Char >= (int)'A' && Char <= (int)'Z') ? (Char + 32) : Char;
    };

    template<class SymbolT1 = char, class SymbolT2 = char>
    bool CompareStringN(const SymbolT1* string1, const SymbolT2* string2, size_t length)
    {
        for (size_t i = 0; i < length; i++)
        {
            if (InlToLower(string1[i]) != InlToLower(string2[i]))
                return false;

            if (string1[i] == (SymbolT1)(NULL))
                return true;
        }
        return true;
    }

    template<class SymbolT = char>
    bool FilterForSpoof(const SymbolT* String_, const size_t StringLength_)
    {
        return
            !CompareStringN<SymbolT, char>(String_, E("System Serial Number"), 20) &&
            !CompareStringN<SymbolT, char>(String_, E("Default string"), 14) &&
            !CompareStringN<SymbolT, char>(String_, E("System Version"), 14) &&
            !CompareStringN<SymbolT, char>(String_, E("To Be Filled By O.E.M."), 22) &&
            !CompareStringN<SymbolT, char>(String_, E("None"), 4);
    }


    inline EFI_STATUS GetSystemTable(const EFI_GUID& Guid, EFI_PHYSICAL_ADDRESS* Table)
    {
        if(const auto NumberOfTableEntries = gST->NumberOfTableEntries)
        {
            for (UINTN TableNumber = 0; TableNumber < NumberOfTableEntries; ++TableNumber)
            {
                const auto& [VendorGuid, VendorTable] = gST->ConfigurationTable[TableNumber];
                if(InlineIsEqualGUID(VendorGuid, Guid))
                {
                    *Table = reinterpret_cast<EFI_PHYSICAL_ADDRESS>(VendorTable);
                    return EFI_SUCCESS;
                }
            }
        }
        return 0xC0000225L;
    }

    inline void FillStringRandomChars(char* String_, const size_t StringLength_)
    {
        auto RandomComponent = LocalRandomComponent;
        for (size_t i = 0; i < StringLength_; ++i)
        {
            RandomComponent.NextSeed();
            RandomComponent.AddSeed(String_[i]);
            if (String_[i] >= '0' && String_[i] <= '9')
            {
                String_[i] = static_cast<char>(RandomComponent.RangeInt(48, 57));
            }
            else if (String_[i] >= 'A' && String_[i] <= 'Z')
            {
                String_[i] = static_cast<char>(RandomComponent.RangeInt(65, 90));
            }
            else if (String_[i] >= 'a' && String_[i] <= 'z')
            {
                String_[i] = static_cast<char>(RandomComponent.RangeInt(97, 122));
            }
        }
    }

    inline void FillStringRandomCharsWide(wchar_t* String_, const size_t StringLength_)
    {
        auto RandomComponent = LocalRandomComponent;

        for (size_t i = 0; i < StringLength_; ++i)
        {
            RandomComponent.NextSeed();
            RandomComponent.AddSeed(static_cast<char>(String_[i]));
            if (String_[i] >= L'0' && String_[i] <= L'9')
            {
                String_[i] = static_cast<wchar_t>(RandomComponent.RangeInt(48, 57));
            }
            else if (String_[i] >= L'A' && String_[i] <= L'Z')
            {
                String_[i] = static_cast<wchar_t>(RandomComponent.RangeInt(65, 90));
            }
            else if (String_[i] >= L'a' && String_[i] <= L'z')
            {
                String_[i] = static_cast<wchar_t>(RandomComponent.RangeInt(97, 122));
            }
        }
    }

    auto FindStartIndex(auto* String_, const size_t StringLen)
    {
        if (StringLen <= 6)
        {
            if (StringLen > 3)
            {
                constexpr size_t NewLength = 2;
                return std::tuple{ &String_[StringLen - NewLength], NewLength };
            }
            return std::tuple{ String_, StringLen };
        }
        if (StringLen <= 12)
        {
            constexpr size_t NewLength = 5;
            return std::tuple{ &String_[StringLen - NewLength], NewLength };
        }
        const size_t CalcLength = StringLen / 3;
        return std::tuple{ &String_[StringLen - CalcLength], CalcLength };
    }

    inline void FillStringRandomCharsCalc(char* String_, const size_t StringLength_)
    {
        if (!FilterForSpoof(String_, StringLength_))
            return;

        auto [SerialStart, SerialLen] = FindStartIndex(String_, StringLength_);

        FillStringRandomChars(SerialStart, SerialLen);
    }

    inline void FillStringRandomCharsHex(char* String_, const size_t StringLength_)
    {
        if (!FilterForSpoof(String_, StringLength_))
            return;

        auto RandomComponent = LocalRandomComponent;
        for (size_t i = 0; i < StringLength_; ++i)
        {
            RandomComponent.NextSeed();
            RandomComponent.AddSeed(String_[i]);
            if (String_[i] >= '0' && String_[i] <= '9')
            {
                String_[i] = static_cast<char>(RandomComponent.RangeInt(48, 57));
            }
            else if (String_[i] >= 'A' && String_[i] <= 'Z')
            {
                String_[i] = static_cast<char>(RandomComponent.RangeInt(65, 70));
            }
            else if (String_[i] >= 'a' && String_[i] <= 'z')
            {
                String_[i] = static_cast<char>(RandomComponent.RangeInt(97, 102));
            }
        }
    }

    inline void FillStringRandomCharsCalcHex(char* String_, const size_t StringLength_)
    {
        if (!FilterForSpoof(String_, StringLength_))
            return;

        auto [SerialStart, SerialLen] = FindStartIndex(String_, StringLength_);

        FillStringRandomCharsHex(SerialStart, SerialLen);
    }

    inline GUID FillRandomGuid(const GUID& Guid, const uint32_t Seed)
    {
        GUID Output = Guid;
        auto RandomComponent = Stl::Random(Seed);
        RandomComponent.AddSeed(Output.Data1);
        Output.Data1 = RandomComponent.NextUInt32();
        RandomComponent.AddSeed(Output.Data2);
        Output.Data2 = RandomComponent.NextUInt16();
        RandomComponent.AddSeed(Output.Data3);
        Output.Data3 = RandomComponent.NextUInt16();
        for (int J = 0; J < 6; ++J)
            Output.Data4[J] = RandomComponent.NextByte();
        Output.Data3 = Output.Data3 & 0xFFF | 0x4000;
        Output.Data4[0] = Output.Data4[0] & 0x3F | 0x80;
        return Output;
    }

    inline uint8_t* FillRandomBytes(uint8_t* Bytes, const size_t Size)
	{
		auto RandomComponent = LocalRandomComponent;

		for (size_t i = 0; i < Size; ++i)
		{
			RandomComponent.NextSeed();
			RandomComponent.AddSeed(Bytes[i]);
			Bytes[i] = RandomComponent.NextByte();
		}

		return Bytes;
	}

    void SpoofSmBios(_SMBIOS3_TABLE_HEADER* SMBiosEntry)
    {
		if ((SMBiosEntry->MajorVersion < 2) || ((SMBiosEntry->MajorVersion == 2) && (SMBiosEntry->MinorVersion < 7))) {
            SMBios::mMaxLen = SMBIOS_STRING_MAX_LENGTH;
		}
		else if (SMBiosEntry->MajorVersion < 3) {
            SMBios::mMaxLen = SMBIOS_TABLE_MAX_LENGTH;
		}
		else {
            SMBios::mMaxLen = SMBIOS_3_0_TABLE_MAX_LENGTH;
		}

        for (auto MemoryDevice = SMBios::FSMBiosHeaderIterator<SMBIOS_TABLE_TYPE17>(SMBiosEntry, SMBIOS_TYPE_MEMORY_DEVICE); MemoryDevice; ++MemoryDevice)
        {
            RandomSeedReset SeedState(&LocalRandomComponent);

            UINTN StringLength;
            if (const auto PartNumber = SMBios::GetSmbiosStringById(
                MemoryDevice.Header(),
                MemoryDevice->PartNumber,
                &StringLength))
            {
                FillStringRandomCharsHex(PartNumber, StringLength);
            }
        }

        if (auto BaseBoard = SMBios::FSMBiosHeaderIterator<SMBIOS_TABLE_TYPE2>(SMBiosEntry, SMBIOS_TYPE_BASEBOARD_INFORMATION))
		{
            RandomSeedReset SeedState(&LocalRandomComponent);

			UINTN StringLength;
			if (const auto SerialNumber = SMBios::GetSmbiosStringById(
                BaseBoard.Header(),
                BaseBoard->SerialNumber, &StringLength))
			{
                if (FilterForSpoof(SerialNumber, StringLength))
                    FillStringRandomChars(SerialNumber, StringLength);
			}
		}

        if (auto SystemEnclosure = SMBios::FSMBiosHeaderIterator<SMBIOS_TABLE_TYPE3>(SMBiosEntry, SMBIOS_TYPE_SYSTEM_ENCLOSURE))
		{
            RandomSeedReset SeedState(&LocalRandomComponent);
            
			UINTN StringLength;
			if (const auto SerialNumber = SMBios::GetSmbiosStringById(
                SystemEnclosure.Header(),
                SystemEnclosure->SerialNumber, &StringLength))
			{
                if (FilterForSpoof(SerialNumber, StringLength))
                    FillStringRandomChars(SerialNumber, StringLength);
			}
		}
        
        if (auto BIOSInfo = SMBios::FSMBiosHeaderIterator<SMBIOS_TABLE_TYPE1>(SMBiosEntry, SMBIOS_TYPE_SYSTEM_INFORMATION))
		{
            RandomSeedReset SeedState(&LocalRandomComponent);

            BIOSInfo->Uuid = FillRandomGuid(BIOSInfo->Uuid, LocalRandomSeed);

			UINTN StringLength;
			if (const auto SerialNumber = SMBios::GetSmbiosStringById(
                BIOSInfo.Header(),
                BIOSInfo->SerialNumber, &StringLength))
			{
                if (FilterForSpoof(SerialNumber, StringLength))
                    FillStringRandomChars(SerialNumber, StringLength);
			}
		}

        if (auto ProcessorInformation = SMBios::FSMBiosHeaderIterator<SMBIOS_TABLE_TYPE4>(SMBiosEntry, SMBIOS_TYPE_PROCESSOR_INFORMATION))
        {
            RandomSeedReset SeedState(&LocalRandomComponent);

            UINTN StringLength;
            if (const auto SerialNumber = SMBios::GetSmbiosStringById(
                ProcessorInformation.Header(),
                ProcessorInformation->SerialNumber, &StringLength))
            {
                if (FilterForSpoof(SerialNumber, StringLength))
                    FillStringRandomChars(SerialNumber, StringLength);
            }
        }

        /*if (auto Battery = SMBios::FSMBiosHeaderIterator<SMBIOS_TABLE_TYPE22>(SMBiosEntry, SMBIOS_TYPE_PORTABLE_BATTERY))
		{
            RandomSeedReset SeedState(&LocalRandomComponent);

			UINTN StringLength;

			if (const auto SerialNumber = SMBios::GetSmbiosStringById(
                Battery.Header(),
                Battery->SerialNumber, &StringLength))
			{
                FillStringRandomCharsCalc(SerialNumber, StringLength);
			}

            Battery->SBDSSerialNumber = static_cast<uint16_t>(LocalRandomComponent.NextUInt32());
            Battery->SBDSManufactureDate = static_cast<uint16_t>(LocalRandomComponent.NextUInt32());
		}*/

        /*if (auto PowerSupply = SMBios::FSMBiosHeaderIterator<SMBIOS_TABLE_TYPE39>(SMBiosEntry, SMBIOS_TYPE_SYSTEM_POWER_SUPPLY))
		{
            RandomSeedReset SeedState(&LocalRandomComponent);

			UINTN StringLength;

			if (const auto SerialNumber = SMBios::GetSmbiosStringById(
                PowerSupply.Header(),
                PowerSupply->SerialNumber, &StringLength))
			{
                if(FilterForSpoof(SerialNumber, StringLength))
                    FillStringRandomChars(SerialNumber, StringLength);
			}
		}*/
    }
}

