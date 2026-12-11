class ffiles
{
private:
public:
	HANDLE file;
	FILE_BASIC_INFORMATION fbi;
	bool save_fbi;

	ffiles() : file(nullptr) {}

	ffiles(const wchar_t* file_path, bool isDir = false, bool saveFbi = true) {
		open(file_path, isDir, saveFbi);
	}

	~ffiles() {
		close();
	}

	//get file attr & times
	auto get_fbi() {
		IO_STATUS_BLOCK io_block;
		FILE_BASIC_INFORMATION fbi_{};
		FC(ntdll, NtQueryInformationFile, file, &io_block, &fbi_, 0x28u, (FILE_INFORMATION_CLASS)4);
		return fbi_;
	}

	bool set_fbi(const FILE_BASIC_INFORMATION& fbi) {
		IO_STATUS_BLOCK io_block;
		return !FC(ntdll, NtSetInformationFile, file, &io_block, (pv)&fbi, 0x28u, (FILE_INFORMATION_CLASS)4);
	}

	//open & close file
	bool open(const wchar_t* file_path, bool isDir = false, bool saveFbi = true)
	{
		auto unc_path = get_unc_str(file_path);
		auto obj_attr = get_obj_attr(&unc_path);

		auto back_str = xorstr("SeBackupPrivilege");
		auto rest_str = xorstr("SeRestorePrivilege");

		privilege_mgr(back_str.crypt_get(), true);
		privilege_mgr(rest_str.crypt_get(), true);

		u32 dirflags = isDir ? FILE_DIRECTORY_FILE : FILE_NON_DIRECTORY_FILE;

		IO_STATUS_BLOCK io_block;
		auto ret = FC(ntdll, NtCreateFile, &file,
			FILE_GENERIC_READ | FILE_GENERIC_WRITE,
			&obj_attr,
			&io_block,
			NULL,
			0,
			FILE_SHARE_READ | FILE_SHARE_WRITE,
			FILE_OPEN,
			FILE_OPEN_FOR_BACKUP_INTENT | FILE_OPEN_REMOTE_INSTANCE |
			dirflags | FILE_SYNCHRONOUS_IO_NONALERT | FILE_WRITE_THROUGH,
			NULL,
			0);

		privilege_mgr(back_str.get(), false);
		privilege_mgr(rest_str.get(), false);

		if (ret) {
			file = nullptr;
			return false;
		}

		else {
			if (saveFbi) {
				save_fbi = saveFbi;
				fbi = get_fbi();
			}
		}

		return true;
	}

	bool is_opened() {
		return file != nullptr;
	}
	
	void close() {
		if (file) {
			if (save_fbi) {
				set_fbi(fbi);
			}
			FC(kernel32, CloseHandle, file);
			file = nullptr;
		}
	}

	//read & write file
	auto read_file(u32 prealloc_size = 0) {
		auto file_size = FC(kernel32, GetFileSize, file, nullptr);
		auto buff = FC(kernel32, VirtualAlloc, 0, prealloc_size + file_size, MEM_COMMIT, PAGE_READWRITE);
		FC(kernel32, ReadFile, file, buff, file_size, 0, 0);
		return std::pair<pv, u32>(buff, file_size);
	}

	bool write_file(pv buff, u32 file_size, u32 file_off = 0) {
		LARGE_INTEGER off{};
		off.QuadPart = file_off;
		IO_STATUS_BLOCK io_block;
		auto ret = !FC(ntdll, NtWriteFile, file, nullptr, nullptr, nullptr, &io_block, buff, file_size, &off, nullptr);
		FC(kernel32, FlushFileBuffers, file);
		return ret;
	}
};