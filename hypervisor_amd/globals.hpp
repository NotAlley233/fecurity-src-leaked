#define PE_STRUCT


//internal defs
#include <fclang_defs.hpp>
#include <stl/types.hpp>
#include <stl/crypt_str.hpp>
#include <stl/string.hpp>
#include <utils/shared/utils.hpp>

//extern u64 VmExitHandler(void*, void*, class VM_CONTEXT_AMD*);
//
//template <typename Fty, typename... ArgTypes>
//auto CallType(Fty Ptr, ArgTypes... Args) {
//    return reinterpret_cast<Fty>(reinterpret_cast<pb>(&VmExitHandler) - (pb)Ptr)(Args...);
//}

#include <bitset>

#include <utils/kernel/kernel.hpp>

#pragma comment(linker, "/MERGE:.rdata=.data")





#include <ntifs.h>
#include <windef.h>
#include <stdint.h>
#include <functional>
#include <utils/kernel/paging.hpp>

#include "internals.h"

#include "../headers/shared_data_hv.hpp"

#include "shared/debug.hpp"

#include "helpers.hpp"

#include "utils/core_data.hpp"

#include "shared/reservedpages.hpp"

#include "Zydis/Zydis.h"

namespace Svm
{
    struct Vmcb;
}

inl Svm::Vmcb* GetVmcb()
{
    return reinterpret_cast<decltype(&GetVmcb)>(&mapper_ctx_hv.GetVmcbShellCode[0])();

    //return
    //    *reinterpret_cast<Svm::Vmcb**>(
    //        *reinterpret_cast<u64*>(*reinterpret_cast<u64*>(__readgsqword(0) + mapper_ctx_hv.OffsetVmcbBase) +
    //            mapper_ctx_hv.OffsetVmcbLink) + mapper_ctx_hv.OffsetVmcb);
}

ainl void* __cdecl memset(void* _Dst, int _Val, size_t _Size)
{
    _stosb(_Dst, _Val, _Size);
    return _Dst;
}

ainl void* __cdecl memmove(void* a1, const void* Src, size_t Size)
{
    _movsb(a1, (pb)Src, Size);
    return a1;
}

ainl void* __cdecl memcpy(void* a1, const void* Src, size_t Size)
{
    _movsb(a1, (pb)Src, Size);
    return a1;
}