#define PE_STRUCT

//internal defs
#include <fclang_defs.hpp>

#include <stl/types.hpp>

#include <stl/crypt_str.hpp>

#include <stl/string.hpp>
#include <utils/shared/utils.hpp>



//base win defs
//#include <array>
#include <bitset>
//#include <tuple>
//#include <immintrin.h>

#include <utils/kernel/kernel.hpp>

#pragma comment(linker, "/MERGE:.rdata=.data")
//#pragma comment(linker, "/MERGE:.pdata=INIT")
//#pragma comment(linker, "/MERGE:.retplne=INIT")

//globals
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