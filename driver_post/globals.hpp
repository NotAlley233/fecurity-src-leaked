#define PE_STRUCT
#define __INTRIN_H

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

//#pragma comment(linker, "/MERGE:.rdata=.text")
//#pragma comment(linker, "/MERGE:.pdata=INIT")
//#pragma comment(linker, "/MERGE:.retplne=INIT")

//globals

#include <ntifs.h>
#include <windef.h>
#include <stdint.h>
#include <functional>

//#include <cassert>
//#include <fstring.hpp>

volatile pv Kbase2;

#include "internals.h"

#include "../headers/shared_data_hv.hpp"
#include "../headers/shared_data.hpp"
#include "../headers/sdk/hypevisor_sdk.hpp"

#include "utils/crt.hpp"
#include "utils/manual_import.hpp"


#include "helpers.hpp"
#include "utils/self_unload.hpp"
#include "utils/boot_restore.hpp"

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