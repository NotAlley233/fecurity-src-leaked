#pragma once


//#include "../utils/uefi/edk2/MdePkg/Include/Pi/PiHob.h"

namespace Efi
{
    namespace SMBios
    {
        inline EFI_GUID ProtocolGuid = { 0x3583ff6, 0xcb36, 0x4940, { 0x94, 0x7e, 0xb9, 0xb3, 0x9f, 0x4a, 0xfa, 0xf7} };

        inline EFI_SMBIOS_PROTOCOL* mSmbios = nullptr;
        inline UINTN                mMaxLen = 0;

        inline SMBIOS_STRUCTURE_POINTER CreateSmBiosStructure(UINT8* Raw)
        {
            return {
                .Raw = Raw
            };
        }

        inline SMBIOS_STRUCTURE_POINTER CreateSmBiosStructure(SMBIOS_STRUCTURE_TABLE* Table)
        {
            return {
                .Raw = reinterpret_cast<UINT8*>(Table->TableAddress)
            };
        }

        
        inline SMBIOS_STRUCTURE_POINTER GetNext(int& TableLength, const SMBIOS_STRUCTURE_POINTER& Current)
        {
            int Length = Current.Hdr->Length;
            if (TableLength >= Length)
            {
                for (auto i = reinterpret_cast<WORD*>(Current.Raw + Length); 
                    i <= reinterpret_cast<WORD*>(Current.Raw + TableLength - 2); 
                    i = reinterpret_cast<WORD*>(reinterpret_cast<char*>(i) + 1))
                {
                    if (!*i)
                    {
                        const auto Result = i + 1;

                        TableLength -= reinterpret_cast<uint8_t*>(Result) - Current.Raw;

                        return { .Raw = reinterpret_cast<uint8_t*>(Result) };
                    }
                }
            }
            return { nullptr };
        }

        inline EFI_STATUS FindTableByType(SMBIOS_STRUCTURE_TABLE* Entry, SMBIOS_STRUCTURE_POINTER* Out, UINT8 Type)
        {
            auto TableLength = static_cast<int>(Entry->TableLength);

            SMBIOS_STRUCTURE_POINTER Table;
            Table.Raw = reinterpret_cast<uint8_t*>(Entry->TableAddress);

            while(Table.Hdr != nullptr && Table.Hdr->Type != SMBIOS_TYPE_END_OF_TABLE)
            {
                if (Table.Hdr->Type == Type)
                {
                    *Out = Table;
                    return EFI_SUCCESS;
                }

                Table = GetNext(TableLength, Table);
            }
            
            return 0xC0000225L;
        }

        template<class T = SMBIOS_STRUCTURE>
        class FSMBiosHeaderIterator
        {
            SMBIOS_STRUCTURE_POINTER Table;
            int TableLength;
            SMBIOS_TYPE TargetType = 0;
            EFI_STATUS HandleResult;
            SMBIOS_STRUCTURE_POINTER CurrentIteratorObject;
        public:
            FSMBiosHeaderIterator& operator++()
            {
                HandleResult = EFI_NOT_FOUND;
                while (Table.Hdr != nullptr && TableLength && Table.Hdr->Type != SMBIOS_TYPE_END_OF_TABLE)
                {
                    CurrentIteratorObject = Table;
                    Table = GetNext(TableLength, Table);
                    if (CurrentIteratorObject.Hdr->Type == TargetType)
                    {
                        HandleResult = EFI_SUCCESS;
                        break;
                    }
                }
                return *this;
            }

            [[nodiscard]] SMBIOS_STRUCTURE* Header() const
            {
                return CurrentIteratorObject.Hdr;
            }

            T* operator->() const
            {
                return reinterpret_cast<T*>(CurrentIteratorObject.Raw);
            }

            explicit operator bool() const
            {
                return HandleResult == EFI_SUCCESS;
            }

            explicit FSMBiosHeaderIterator(_SMBIOS3_TABLE_HEADER* Entry, SMBIOS_TYPE Type)
            {
                Table.Raw = reinterpret_cast<uint8_t*>(Entry->StructureTableAddress);
                TableLength = static_cast<int>(Entry->StructureTableMaximumSize);
                TargetType = Type;
                operator++();
            }
        };

        inline EFI_STATUS FindTableByType(_SMBIOS3_TABLE_HEADER* Entry, SMBIOS_STRUCTURE_POINTER* Out, UINT8 Type)
        {
            auto TableLength = static_cast<int>(Entry->StructureTableMaximumSize);

            SMBIOS_STRUCTURE_POINTER Table;
            Table.Raw = reinterpret_cast<uint8_t*>(Entry->StructureTableAddress);

            while (Table.Hdr != nullptr && Table.Hdr->Type != SMBIOS_TYPE_END_OF_TABLE)
            {
                if (Table.Hdr->Type == Type)
                {
                    *Out = Table;
                    return EFI_SUCCESS;
                }

                Table = GetNext(TableLength, Table);
            }

            return 0xC0000225L;
        }


        inline char* GetSmbiosStringById(EFI_SMBIOS_TABLE_HEADER* Head, SMBIOS_TABLE_STRING StringId, UINTN* StringLen)
        {
            char* CharInStr = reinterpret_cast<char*>(Head) + Head->Length;
            UINTN Size = Head->Length;
            UINTN StringsNumber = 0;
            UINTN StrLen;
            char* String = nullptr;
            while (*CharInStr != 0 || *(CharInStr + 1) != 0) {
                if (*CharInStr == 0) {
                    Size += 1;
                    CharInStr++;
                }
                String = CharInStr;
                for (StrLen = 0; StrLen < mMaxLen; StrLen++) {
                    if (*(CharInStr + StrLen) == 0) {
                        break;
                    }
                }
                *StringLen = StrLen;
                if (StrLen == mMaxLen) {
                    return nullptr;
                }
                CharInStr += StrLen;
                Size += StrLen;
                StringsNumber += 1;
                if (StringsNumber == StringId) {
                    break;
                }
            }
            return String;
        }

        inline void IterateAllStrings(EFI_SMBIOS_TABLE_HEADER* Head, UINTN StringsCount, void(*Cb)(const char*, UINTN))
        {
            char* CharInStr = reinterpret_cast<char*>(Head) + Head->Length;
            UINTN Size = Head->Length;
            UINTN StrLen;
            while (StringsCount-- && *CharInStr != 0 || *(CharInStr + 1) != 0) {
                if (*CharInStr == 0) {
                    Size += 1;
                    CharInStr++;
                }
                for (StrLen = 0; StrLen < mMaxLen; StrLen++) {
                    if (*(CharInStr + StrLen) == 0) {
                        break;
                    }
                }
                if (StrLen == mMaxLen) {
                    break;
                }
                Cb(CharInStr, StrLen);
                CharInStr += StrLen;
                Size += StrLen;
            }
        }

    }
}
