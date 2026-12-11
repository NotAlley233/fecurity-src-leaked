#include <windows.h>
#include <winternl.h>
#include <iostream>
#include <shlwapi.h>
#include <fstream>
//#include <filesystem>

#include <stl/crypt_str.hpp>
#include <stl/string.hpp>

#include "defs.hpp"

#include <fclang_defs.hpp>

#define INCLUDE_APPLICATION_RESOURCES
#define INCLUDE_APPLICATION_RESOURCES_CHECKSUM
#define INCLUDE_APPLICATION_RESOURCES_UTILS
#include "../headers/shared_data.hpp"

#include <utils/usermode/importer.hpp>

#include "helpers/utils.hpp"
#include "helpers/files_helper.hpp"
#include "helpers/boot_state_parsrer.hpp"
#include "helpers/prep_system.hpp"
#include "helpers/cpuid.hpp"

#include <utils/pe/pe_file.hpp>
#include <utils/shared/utils.hpp>
#include "helpers/pe_file.hpp"

#include "vmp/lic.hpp"

//#pragma comment(lib, "shlwapi.lib")
//#pragma comment(lib, "ntdll.lib")