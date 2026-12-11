#include <stl/array.hpp>

//void RestoreBootPartState()
//{
//	//check need repair boot files
//	if (!mapper_ctx.need_restore)
//		return;
//
//	//boot dirs utils
//	auto restore_dir_times = [](bool first) {
//		for (auto i = --mapper_ctx.boot_folders.end(); i >= mapper_ctx.boot_folders.begin(); --i) {
//			const auto& dir = *i;
//
//			UNICODE_STRING fp_unc;
//			fp_unc.Buffer = (wchar_t*)&dir.path[0];
//			fp_unc.Length = ((fstring<wchar_t>*)dir.path)->len() * 2;
//			fp_unc.MaximumLength = fp_unc.Length + 2;
//
//			//open dir
//			auto ret = face_fs::openfile(&fp_unc, true, FILE_GENERIC_READ | FILE_GENERIC_WRITE);
//			if (!ret && !first) {
//				PostCallAssert(0xface44);
//			}
//
//			//restore fbi
//			face_fs::setbasicinfo(ret, dir.fbi);
//
//			//cleanup
//			ImpCall(ZwClose, ret);
//		}
//	};
//
//	//restore dir times
//	restore_dir_times(true);
//
//	//check file available
//	fstaticvector<std::pair<HANDLE, MapFileStateCtx*>, 2> bfiles;
//	for (auto& file : mapper_ctx.boot_files)
//	{
//		UNICODE_STRING fp_unc;
//		fp_unc.Buffer = (wchar_t*)&file.path[0];
//		fp_unc.Length = ((fstring<wchar_t>*)file.path)->len() * 2;
//		fp_unc.MaximumLength = fp_unc.Length + 2;
//
//		auto ret = face_fs::openfile(&fp_unc, false, FILE_GENERIC_READ | FILE_GENERIC_WRITE);
//		if (!ret) {
//			PostCallAssert(0xface2);
//		}
//
//		//restore fbi
//		face_fs::setbasicinfo(ret, file.fbi);
//
//		//save handle
//		bfiles.push_back(std::pair(ret, &file));
//	}
//
//	//restore dir times
//	restore_dir_times(true);
//
//	//restore files
//	for (const auto& file1 : bfiles)
//	{
//		auto ret = file1.first;
//		auto& file = *file1.second;
//
//		//read file
//		auto buff = KAlloc(file.size);
//		face_fs::read(ret, buff.first, file.size);
//
//		//restore header
//		__memcpy(buff.first, (pv)file.nt_headers, 0x1000);
//
//		//restore patches
//		u32 val = 0xC0000428; bool patchFail{};
//		for (const auto& off : file.unpatch_offs) {
//			if (off) {
//				//in buffer check
//				if (off > (file.size - 4)) {
//					patchFail = true;
//					goto force_exit;
//				}
//
//				//unpatch offset
//				*(u32*)((pb)buff.first + off) = val;
//			}
//		}
//
//		//write file
//		face_fs::write(ret, buff.first, file.size);
//
//		//restore size
//		face_fs::setsize(ret, file.size);
//
//		//restore fbi
//		force_exit:
//		face_fs::setbasicinfo(ret, file.fbi);
//
//		//cleanup
//		ImpCall(ZwClose, ret);
//		KFree(buff);
//
//		//unpatch failed
//		if (patchFail) {
//			PostCallAssert(0xface33);
//		}
//	}
//
//	//restore dir times
//	restore_dir_times(false);
//}
