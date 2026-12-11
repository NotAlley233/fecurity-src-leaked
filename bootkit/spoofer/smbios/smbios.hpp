namespace smbios
{
    int CheckEntry(SMBIOS_STRUCTURE_TABLE* entry)
    {
        if (!entry)
            return 0;

        char* pointer = (char*)entry;
        int checksum = 0;
        int length = entry->EntryPointLength;
        for (int i = 0; i < length; i++) {
            checksum = checksum + (int)pointer[i];
        }

        return (checksum == 0);
    }

    void* FindBySignature() 
    {
        int signature = EFI_SIGNATURE_32('_', 'S', 'M', '_');

        for (long offset = 0xf0000; offset < 0xfffff; offset += 0x10)
        {
            if (*(int*)(offset) == signature && CheckEntry((SMBIOS_STRUCTURE_TABLE*)offset))
            {
                return (void*)offset;
            }
        }

        return 0;
    }

    void* FindByConfig()
    {
        EFI_PHYSICAL_ADDRESS* table;
        EFI_STATUS status = LibGetSystemConfigurationTable(&SmbiosTableGuid, (void**)&table);
        if (status == EFI_SUCCESS)
            return table;

        status = LibGetSystemConfigurationTable(&Smbios3TableGuid, (void**)&table);
        if (status == EFI_SUCCESS)
            return table;

        return 0;
    }

    void* GetFirstGuidHob(EFI_GUID* guid)
    {
        void* list = GetHobList();
        return GetNextGuidHob(guid, list);
    }

    void* FindByHob()
    {
        EFI_PHYSICAL_ADDRESS* table;
        EFI_PEI_HOB_POINTERS guidHob;

        guidHob.Raw = GetFirstGuidHob(&SmbiosTableGuid);

        if (guidHob.Raw != 0)
        {
            table = (EFI_PHYSICAL_ADDRESS*)GET_GUID_HOB_DATA(guidHob.Guid);
            if (table != 0)
            {
                return (void*)table;
            }
        }

        guidHob.Raw = GetFirstGuidHob(&Smbios3TableGuid);

        if (guidHob.Raw != 0)
        {
            table = (EFI_PHYSICAL_ADDRESS*)GET_GUID_HOB_DATA(guidHob.Guid);
            if (table != 0)
            {
                return (void*)table;
            }
        }

        return 0;
    }


    SMBIOS_STRUCTURE_TABLE* FindEntry()
    {
        SMBIOS_STRUCTURE_TABLE* address = (SMBIOS_STRUCTURE_TABLE*)FindBySignature();
        if (address)
            return address;

        address = (SMBIOS_STRUCTURE_TABLE*)FindByConfig();
        if (address)
            return address;

        address = (SMBIOS_STRUCTURE_TABLE*)FindByHob();
        if (address)
            return address;

        return nullptr;
    }

   
 

}

void spoof_smbios()
{
	SMBIOS_STRUCTURE_TABLE* smbiosEntry = FindEntry();
}