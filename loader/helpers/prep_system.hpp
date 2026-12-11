
namespace prep_utils 
{
    void disable_kvas() {
        HKEY MemoryManagement; ULONG Value = 3;
        FC(advapi32, RegOpenKeyA, HKEY_LOCAL_MACHINE, E("SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Memory Management"), &MemoryManagement);
        FC(advapi32, RegSetValueExA, MemoryManagement, E("FeatureSettingsOverride"), 0, REG_DWORD, (const BYTE*)&Value, sizeof(Value));
        FC(advapi32, RegSetValueExA, MemoryManagement, E("FeatureSettingsOverrideMask"), 0, REG_DWORD, (const BYTE*)&Value, sizeof(Value));
        FC(kernel32, CloseHandle, MemoryManagement);
    }

    void disable_fastboot() {
        HKEY Power; ULONG Value = 0;
        FC(advapi32, RegOpenKeyA, HKEY_LOCAL_MACHINE, E("SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Power"), &Power);
        FC(advapi32, RegSetValueExA, Power, E("HiberbootEnabled"), 0, REG_DWORD, (const BYTE*)&Value, sizeof(Value));
        FC(kernel32, CloseHandle, Power);
    }

    void disable_hvci() {
        HKEY Key;
        ULONG Value = 0;
        FC(advapi32, RegOpenKeyA, HKEY_LOCAL_MACHINE, E("SYSTEM\\CurrentControlSet\\Control\\DeviceGuard\\Scenarios\\CredentialGuard"), &Key);
        FC(advapi32, RegSetValueExA, Key, E("Enabled"), 0, REG_DWORD, (const BYTE*)&Value, sizeof(Value));
        FC(kernel32, CloseHandle, Key);
        FC(advapi32, RegOpenKeyA, HKEY_LOCAL_MACHINE,  E("SYSTEM\\CurrentControlSet\\Control\\DeviceGuard\\Scenarios\\HypervisorEnforcedCodeIntegrity"), &Key);
        FC(advapi32, RegSetValueExA, Key, E("Enabled"), 0, REG_DWORD, (const BYTE*)&Value, sizeof(Value));
        FC(kernel32, CloseHandle, Key);
        FC(shell32, ShellExecuteA, 0, E("open"), E("cmd"), E("reg add \"HKLM\\SYSTEM\\CurrentControlSet\\Control\\DeviceGuard\\Scenarios\\HypervisorEnforcedCodeIntegrity\" /v \"Enabled\" /t REG_DWORD /d 0 /f"), NULL, SW_HIDE);
        FC(shell32, ShellExecuteA, 0, E("open"), E("cmd"), E("reg add \"HKLM\\SYSTEM\\CurrentControlSet\\Control\\DeviceGuard\\Scenarios\\HypervisorEnforcedCodeIntegrity\" /v \"Locked\" /t REG_DWORD /d 0 /f"), NULL, SW_HIDE);
    }
    
    void enable_hyperv() {
        FC(shell32, ShellExecuteA, 0, E("open"), E("cmd"), E("/C bcdedit /set hypervisorlaunchtype auto"), NULL, SW_HIDE);
    }

    void disable_debug() {
        FC(shell32, ShellExecuteA, 0, E("open"), E("cmd"), E("/C bcdedit /debug off"), NULL, SW_HIDE);
    }

    void disable_testsign() {
        FC(shell32, ShellExecuteA, 0, E("open"), E("cmd"), E("/C bcdedit -set TESTSIGNING OFF"), NULL, SW_HIDE);
    }

    void delete_svc(const char* name) 
    {
        auto [ServicesList, ServicesCount] = get_svc_list(SERVICE_ACTIVE, SERVICE_WIN32);

        for (unsigned long i = 0; i < ServicesCount; i++)
        {
            if (((fstring<char>*)ServicesList[i].lpServiceName)->compare(name, false, true) &&
                ServicesList[i].ServiceStatusProcess.dwCurrentState == SERVICE_RUNNING)
            {
                const auto ServiceName = ServicesList[i].lpServiceName;
                auto ServicesManager = FC(advapi32, OpenSCManagerA, 0, 0, SC_MANAGER_ALL_ACCESS);
                auto Service = FC(advapi32, OpenServiceA, ServicesManager, ServiceName, SERVICE_ALL_ACCESS);

                SERVICE_STATUS ServiceStatus;
                FC(advapi32, ControlService, Service, SERVICE_CONTROL_STOP, &ServiceStatus);
                FC(advapi32, DeleteService, Service);
                FC(advapi32, CloseServiceHandle, ServicesManager);
            }
        }

        mem_free(ServicesList);
    }

    void disable_prefetch() {
        delete_svc(E("SysMain"));
    }

    void disable_eventlog() {
        delete_svc(E("EventLog"));
    }

    void set_cur_default_windows() {
        FC(shell32, ShellExecuteA, 0, E("open"), E("cmd"), E("/C bcdedit /default {current}"), NULL, SW_HIDE);
    }

    noinl bool force_delete(const wchar_t* FilePath)
    {
        HANDLE hFile = FC(kernel32, CreateFileW, FilePath, DELETE, FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0);

        if (hFile == INVALID_HANDLE_VALUE)
            return false;

        auto FRI = (FILE_RENAME_INFO*)alloca(sizeof(FILE_RENAME_INFO) + 0x4);
        FRI->ReplaceIfExists = true;
        FRI->RootDirectory = nullptr;
        FRI->FileNameLength = 4;
        FRI->FileName[0] = L':';
        FRI->FileName[1] = L'~';
        FRI->FileName[2] = L'\0';
        auto ReturnInfo = FC(kernel32, SetFileInformationByHandle, hFile, FileRenameInfo, FRI, sizeof(FILE_RENAME_INFO) + 0x4);
        FC(kernel32, CloseHandle, hFile);

        if (ReturnInfo)
        {
            hFile = FC(kernel32, CreateFileW, FilePath, DELETE, FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0);
            if (hFile == INVALID_HANDLE_VALUE)
                return false;

            FILE_DISPOSITION_INFO FDI = { TRUE };
            FC(kernel32, SetFileInformationByHandle, hFile, FileDispositionInfo, &FDI, sizeof(FDI));
            FC(kernel32, CloseHandle, hFile);
        }

        return ReturnInfo;
    }

    void self_loader_del() {
#ifdef PROD
        wchar_t FileName[256];
        FC(kernel32, GetModuleFileNameW, NULL, FileName, sizeof(FileName));
        force_delete(FileName);
#endif
    }
}

void clean_traces() {
    //prep_utils::disable_kvas();
    prep_utils::enable_hyperv();
    //prep_utils::disable_fastboot();
    prep_utils::disable_prefetch();

    prep_utils::disable_hvci();

    prep_utils::set_cur_default_windows();
    //clean_utils::disable_eventlog(); //TODO FIX
}

extern naked bool HviIsAnyHypervisorPresent();

bool IsCPUAmd();
bool IsCPUIntel();

bool prep_system()
{
    //load libs
    FC(kernel32, LoadLibraryA, E("shell32"));
    FC(kernel32, LoadLibraryA, E("advapi32"));
    FC(kernel32, LoadLibraryA, E("rpcrt4"));

#ifdef PROD
    if (!HviIsAnyHypervisorPresent())
    {
        auto UserResponse = FC(user32, MessageBoxA, NULL,
            E("The hypervisor is not launched!!!\n\nIt must be launched for correct operation.\n\nWe have already launch this for you, you need to restart your computer.\n\n\nWant to restart your computer ?"), E("HyperV Not Launched"), MB_ICONINFORMATION | MB_YESNOCANCEL);

        if (UserResponse == IDYES)
        {
            clean_traces();
            force_reboot();
            force_exit(0);
        }
        else if (UserResponse == IDNO)
        {
            force_exit(0);
            return false;
        }
    }
#endif

    //self delete
    prep_utils::self_loader_del();

    //set title
    wchar_t titleName[64];
    gen_rnd_str(titleName);
    FC(kernel32, SetConsoleTitleW, titleName);

    text_print(E("\n\n\tFecurity Labs. Version: "), White);
    text_print(E("Next "), Green);
    text_print(E("State: "), White);

    if(IsCPUAmd())
    {
        text_print(E("DEV"), Yellow);
    }
    else if(IsCPUIntel())
    {
        text_print(E("STABLE"), LightGreen);
    }
    else
    {
        text_print(E("ERROR"), Red);
    }

    text_print(E(" Stage: "), White);
    text_print(E("2.2\n"), LightGreen);

    text_print(E("\n\tThis version is #Next. If you have any issues please contact with SUPPORT.\n"), Yellow);

    text_print(E("\n\tBuild Date: "), White);
    text_print(E(__DATE__ " " __TIME__), White);
    text_print(E(" (GMT+3)\n"), White);
    
    //check uefi boot
    bool secure_boot_state{};
    bool uefi_boot = is_uefi_firmware(secure_boot_state);
    if (!uefi_boot) {
        text_print(E("\tNot UEFI system! (msinfo32.exe, "), Red);
        text_print(E("\"BIOS Mode\" should be UEFI"), White);
        text_print(E(")\n\n"), Red);

        text_print(E("\tRead the instructions in the section about "), Yellow);
        text_print(E("\"CHECK YOUR SYSTEM INFORMATION\"\n\n\tReinstall Windows after switch BIOS Mode "), White);
        text_print(E("REQUIRED\n"), Red);
        print_docs_link();
        return false;
    }

    //check secure boot
    if (secure_boot_state) {
        text_print(E("\t\"Secure Boot\" NOT DISABLED!"), Red);
        text_print(E(" (We do not work with Secure Boot enabled)\n\n"), White);

        text_print(E("\tRead the instructions in the section about "), Yellow);
        text_print(E("\"DISABLE SECURE BOOT AND TPM\"\n"), White);
        print_docs_link();
        return false;
    }

    //winver check
    ULONG MajorVersion, MinorVersion, BuildNumber;
    FC(ntdll, RtlGetNtVersionNumbers, &MajorVersion, &MinorVersion, &BuildNumber);

    BuildNumber &= 0xffff;

    if (BuildNumber < 19041)
    {
        text_print(E("\n\tWe dont support your Windows Version (winver)\n\n"), Red);
        text_print(E("\tWe support:\n\n"), White);
        text_print(E("\t           Windows 10 (\"https://microsoft.com/en/software-download/windows10\"):\n"), White);
        text_print(E("\t                       2004 Vibranium\n"), White);
        text_print(E("\t                       20H2 Vibranium\n"), White);
        text_print(E("\t                       21H1 Vibranium\n"), White);
        text_print(E("\t                       21H2 Vibranium\n"), White);
        text_print(E("\t                       22H2 Vibranium\n"), LightGreen);
        text_print(E("\t                       Latest builds\n"), LightGreen);
        text_print(E("\t           Windows 11 (\"https://microsoft.com/en/software-download/windows11\"):\n"), White);
        text_print(E("\t                       21H1 Sun Valley\n"), White);
        text_print(E("\t                       22H2 Sun Valley 2\n"), White);
        text_print(E("\t                       23H2 Moment\n"), White);
        text_print(E("\t                       Latest builds\n"), White);
        text_print(E("\n\tInstall \"Pro\" version\n"), White);
        print_docs_link(6);
    }
    //ok!
    return true;
}