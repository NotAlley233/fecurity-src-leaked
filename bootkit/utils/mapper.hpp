enum map_type {
	postcall_id,
	hypevisor_id,
	chead_main_id
};

noinl void relocate_img(pe_file* pe__, u64 RemoteImg, void* LocalImg)
{
	const auto NT_Head = pe__->nt_hdr64;

	//calc reloc delta
	i64 DeltaOffset = RemoteImg - NT_Head->OptionalHeader.ImageBase;
	if (!DeltaOffset) { // No image base shift delta
		return;
	}

	//get reloc data sect
	const auto RIndex = 5;
	typedef struct _RelocEntry { u32 RVA; u32 Size; struct { u16 Offset : 12; u16 Type : 4; } Item[1]; };
	auto RelocEnt = pe__->rva2ptr<_RelocEntry*>(NT_Head->OptionalHeader.DataDirectory[RIndex].VirtualAddress);
	auto RelocSize = NT_Head->OptionalHeader.DataDirectory[RIndex].Size;
	if (!RelocEnt || !RelocSize) {
		return;
	}

	//process reloc table
	auto RelocEnd = (u64)RelocEnt + RelocSize;
	while ((u64)RelocEnt < RelocEnd && RelocEnt->Size)
	{
		//get records count & fix relocs
		u32 RecordsCount = (RelocEnt->Size - 8) >> 1;
		for (u32 i = 0; i < RecordsCount; i++)
		{
			//get fixup type & shift delta
			u16 FixType = RelocEnt->Item[i].Type;
			u16 ShiftDelta = (RelocEnt->Item[i].Offset) % 4096;

			//no reloc
			if (FixType == 0) {
				continue;
			}

			//select type relocation
			if (FixType == 3 || FixType == 10)
			{
				//get reloc fix rva
				u64 FixVA = pe__->rva2ptr<u64>(RelocEnt->RVA);
				if (!FixVA) { // (FIX VMP, Themida, UPX)
					continue;
				}

				//fix reloc
				*(u64*)(FixVA + ShiftDelta) += DeltaOffset;
			}
		}

		//goto next reloc block
		RelocEnt = (_RelocEntry*)((pb)RelocEnt + RelocEnt->Size);
	}
}

noinl bool resolve_import(pe_file* pe__)
{
	const auto NT_Head = pe__->nt_hdr64;

	//get import data
	auto ImportDesc = pe__->rva2ptr<PIMAGE_IMPORT_DESCRIPTOR>(
		NT_Head->OptionalHeader.DataDirectory[1].VirtualAddress);
	const u32 import_desc_sz = NT_Head->OptionalHeader.DataDirectory[1].Size;
	if (!ImportDesc || !import_desc_sz) { //no imports
		return true;
	}

	//process modules
	char* ModuleName = nullptr;
	ANSI_STRING ModNames[100]; int ModNamesCnt = 0;
	while ((ModuleName = pe__->rva2ptr<char*>(ImportDesc->Name)))
	{
		//add to modname to clear list
		ModNames[ModNamesCnt].Buffer = ModuleName;
		ModNames[ModNamesCnt++].MaximumLength = __strlen(ModuleName);

		//process entries
		auto IHData = pe__->rva2ptr<PIMAGE_THUNK_DATA>(ImportDesc->FirstThunk);
		while (IHData->u1.AddressOfData)
		{
			//TODO: Fix this shit
			//only resolve by name (ordinal not support)
			if (IHData->u1.Ordinal & 0x8000000000000000) {
				return false;
			}

			else
			{
				//get import func address & cleanup
				auto IBN = pe__->rva2ptr<PIMAGE_IMPORT_BY_NAME>(IHData->u1.AddressOfData);

				//add to modname to clear list
				auto ImportName = &IBN->Name[0];
				ModNames[ModNamesCnt].Buffer = ImportName;
				ModNames[ModNamesCnt++].MaximumLength = __strlen(ImportName);

				//resolve func rva
				auto FnVA = pe_file(ntos_base, true).get_export_ptr(ImportName);

				if (!FnVA) {
					//_asm
					//{
					//	mov rax, FnVA
					//	int 3
					//}
					return false;
				}

				//set func ptr
				IHData->u1.Function = FnVA;
			}

			//goto next entry
			IHData++;
		}

		//goto next entry
		ImportDesc++;
	}

	//cleanup names
	for (int i = 0; i < ModNamesCnt; ++i) {
		__memzero(ModNames[i].Buffer, ModNames[i].MaximumLength);
	}

	//okaay!!!
	return true;
}

noinl u32 map_image(pb raw_img, pe_file* r_pe, pb& map_base, map_type image_type, pb map_base2 = 0/*FIXME: UPDATE SHIFT MODBASE*/)
{
	//rebase image
	//full remove header

	map_base -= PAGE_4KB;
	if (map_base2) {
		map_base2 -= PAGE_4KB;
	}

	//rebase image
	const pb map_base1 = map_base2 ? map_base2 : map_base;
	relocate_img(r_pe, (u64)map_base1, raw_img);

	//fix import + fix vmprotect
	if (!resolve_import(r_pe)) {
		return 0;
	}

	//copy sects + add 2 cleanup range
	int /*clean_trigger{},*/ clean_cnt{}, pc228{};
	for (int i = 0; i < r_pe->sect_cnt; ++i)
	{
		auto sect = r_pe->get_sect(i).second;

		//handle reloc hole
		/*if ((image_type == chead_main_id) &&
			(sect.va_size >= PAGE_2MB)) {
			clean_trigger = true;
			continue;
		}*/

		const auto va_size = sect.va_size;
		const auto va_addr = map_base + sect.va;

		/*if (image_type == chead_main_id && (sect.name.compare(E(".assets")) || sect.name.compare(E(".shader")))) {
			mapper_ctx.drv_protect_ranges[pc228++] = std::pair(va_addr, sect.raw_size);
		}*/
		/*else if (clean_trigger) {
			mapper_ctx.drv_discard_ranges[clean_cnt++] = std::pair(va_addr, va_size);
		}*/
	    if (image_type == chead_main_id) {
			if(sect.name.compare(E(".assets")) || 
				sect.name.compare(E(".shader")))
			{
				mapper_ctx.drv_protect_ranges[pc228++] = std::pair(va_addr, sect.raw_size);
				//com_printf("0x%x", sect.raw_size);
			}
			else if (
				sect.name.compare(E(".reloc")) || 
				sect.name.compare(E(".vlizer"))) 
			{
				mapper_ctx.drv_discard_ranges[clean_cnt++] = std::pair(va_addr, sect.raw_size);
			}
			else if (sect.flags & IMAGE_SCN_MEM_EXECUTE) 
			{
				if (!sect.name.compare(E("INIT")))
				{
					mapper_ctx.drv_protect_ranges[pc228++] = std::pair(va_addr, sect.raw_size);
					//com_printf("0x%x", sect.raw_size);
				}
				else
				{
					mapper_ctx.drv_discard_ranges[clean_cnt++] = std::pair(va_addr, va_size);
				}
			}
		}

		__memzero(va_addr, va_size);
		__memcpy(va_addr, sect.raw_ptr, sect.raw_size);
	}

	u32 ImageSize = r_pe->nt_hdr64->OptionalHeader.SizeOfImage - PAGE_4KB;

	//set free range (postcall)
	if (image_type == postcall_id) {
		mapper_ctx.payload_self_clean_range = std::pair(map_base, ImageSize);
	}

	return ImageSize;
}