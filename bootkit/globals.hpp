#define PE_STRUCT

//internal defs
#include <fclang_defs.hpp>
#include <stl/types.hpp>
#include <stl/crypt_str.hpp>
#include <stl/string.hpp>
#include <utils/shared/utils.hpp>

//base win defs
#include <array>
#include <bitset>
#include <tuple>
#include <immintrin.h>

#include <utils/kernel/kernel.hpp>

//#pragma comment(linker, "/MERGE:.rdata=.data")
//#pragma comment(linker, "/MERGE:.text=.data")

//globals
#include <ntifs.h>
#include <windef.h>
#include <stdint.h>
#include <functional>

#include <cassert>
#include <stl/string.hpp>
#include <stl/array.hpp>


#include "internals.h"
#include <utils/kernel/paging.hpp>

#include "bytes.hpp"