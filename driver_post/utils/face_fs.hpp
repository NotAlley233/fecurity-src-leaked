namespace face_fs
{
	HANDLE openfile(PUNICODE_STRING path, bool isDir, u32 amode)
	{
		OBJECT_ATTRIBUTES attr;
		InitializeObjectAttributes(&attr, path, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, NULL, NULL);

		u32 dirflags = isDir ? FILE_DIRECTORY_FILE : FILE_NON_DIRECTORY_FILE;

		HANDLE file;
		IO_STATUS_BLOCK io_block;
		auto ret = ImpCall(ZwCreateFile, &file,
			amode,
			&attr,
			&io_block,
			NULL,
			0,
			0,
			FILE_OPEN,
			dirflags | FILE_SYNCHRONOUS_IO_NONALERT | FILE_WRITE_THROUGH,
			NULL,
			0);

		if (ret != STATUS_SUCCESS) {
			file = nullptr;
		}

		return file;
	}

	void read(HANDLE file, pv buff, u32 file_sz, u64 file_off = 0) {
		LARGE_INTEGER file__off;
		IO_STATUS_BLOCK io_block;
		file__off.QuadPart = file_off;
		ImpCall(ZwReadFile, file, nullptr, nullptr, nullptr, &io_block, buff, file_sz, &file__off, nullptr);
	}


	void write(HANDLE file, pv buff, u32 file_sz, u64 file_off = 0) {
		LARGE_INTEGER file__off;
		IO_STATUS_BLOCK io_block;
		file__off.QuadPart = file_off;
		ImpCall(ZwWriteFile, file, nullptr, nullptr, nullptr, &io_block, buff, file_sz, &file__off, nullptr);
	}

	void setbasicinfo(HANDLE file, FILE_BASIC_INFORMATION fbi) {
		IO_STATUS_BLOCK io_block;
		ImpCall(ZwSetInformationFile, file, &io_block, &fbi, 0x28u, (FILE_INFORMATION_CLASS)4);
	}

	void setsize(HANDLE file, u64 file_size) {
		IO_STATUS_BLOCK io_block;
		ImpCall(ZwSetInformationFile, file, &io_block, &file_size, 8, (FILE_INFORMATION_CLASS)0x14);
	}
}
