#include "VMProtectSDK.h"
#pragma comment(lib, "VMProtectSDK64.lib")

enum class VMProtectLicenseType : int
{
    Expiring,
    Lifetime,
};

inl std::pair<char*, char*> VMProtectGetParameterIterator(unsigned char* bUserData, int Parameter)
{
    int ParameterIndex = 0;
    char* iterator = reinterpret_cast<char*>(bUserData);
    char* Start = iterator;
    while (*iterator && iterator != reinterpret_cast<char*>(&bUserData[255]))
    {
        if (*iterator == '!')
        {
            if (ParameterIndex == Parameter)
            {
                return { Start, iterator };
            }

            ParameterIndex++;
            Start = iterator + 1;
        }
        iterator++;
    }
    return { Start, iterator };
}

inl int VMProtectGetParameterInt(unsigned char* bUserData, int Parameter)
{
    auto [s, end] = VMProtectGetParameterIterator(bUserData, Parameter);
    int acum = 0;
    int factor = 1;
    if (s == end)
        return 0;
    if (*s == '-') {
        factor = -1;
        s++;
    }
    while (s != end && (*s >= '0') && (*s <= '9')) {
        acum = acum * 10;
        acum = acum + (*s - 48);
        s++;
    }
    return (factor * acum);
}

inl std::tuple<int, int, int, int> TimestampToDHMS(int TimeInSeconds)
{
    constexpr int MINUTE_IN_SECONDS = 60;
    constexpr int HOUR_IN_SECONDS = 60 * MINUTE_IN_SECONDS;
    constexpr int DAY_IN_SECONDS = 24 * HOUR_IN_SECONDS;
    int Days = TimeInSeconds / DAY_IN_SECONDS;
    TimeInSeconds -= Days * DAY_IN_SECONDS;
    int Hours = TimeInSeconds / HOUR_IN_SECONDS;
    TimeInSeconds -= Hours * HOUR_IN_SECONDS;
    int Minutes = TimeInSeconds / MINUTE_IN_SECONDS;
    TimeInSeconds -= Minutes * MINUTE_IN_SECONDS;
    int Seconds = TimeInSeconds;
    return { Days, Hours, Minutes, Seconds };
}

noinl void check_license(void* Serial, float& FlTimeLeftInSeconds)
{
#ifdef PROD
    int ActivateState;
    int TryCount;
EnterKey:
    TryCount = 0;
    ActivateState = ACTIVATION_NO_CONNECTION;
    text_print(E("\tEnter your key: "));

    char Key[128], SerialNumber[2048];
    __memzero(Key, sizeof(Key));
    __memzero(SerialNumber, sizeof(SerialNumber));

    ULONG ReadLen = 0;
    auto hConsole = FC(kernelbase, GetStdHandle, STD_INPUT_HANDLE);
    FC(kernel32, FlushConsoleInputBuffer, hConsole);
    FC(kernel32, ReadConsoleA, hConsole, Key, sizeof(Key), &ReadLen, nullptr);
    ReadLen -= 2; Key[ReadLen] = 0;
    text_print("\n");

ReTry:
    ActivateState = VMProtectActivateLicense(Key, SerialNumber, 2048);

    /*fstring<char, 256> bootmgr_drive_path(E("CRINGE "));
    bootmgr_drive_path.add_num(ActivateState, false);
    bootmgr_drive_path.add_str("\n\n");
    text_print(bootmgr_drive_path.get(), ConsoleColor::Green);*/

    if (ActivateState == ACTIVATION_OK) {
        //text_print(E("ActivateState\n\n"), ConsoleColor::Green);

        auto SerialNumberState = VMProtectSetSerialNumber(SerialNumber);

        if (SerialNumberState == SERIAL_STATE_SUCCESS)
        {
            VMProtectSerialNumberData SerialData;
            __memzero(&SerialData, sizeof(SerialData));
            VMProtectGetSerialNumberData(&SerialData, sizeof(SerialData));

            text_print(E("\tLicense successfully verified!\n\n"), ConsoleColor::LightGreen);
            text_print(E("\tKey expire in: "), ConsoleColor::Yellow);

            auto TimeLifeInSeconds = VMProtectGetParameterInt(SerialData.bUserData, 0);
            auto Type = static_cast<VMProtectLicenseType>(VMProtectGetParameterInt(SerialData.bUserData, 1));

            FlTimeLeftInSeconds = static_cast<float>(TimeLifeInSeconds);

            if (Type == VMProtectLicenseType::Lifetime)
            {
                text_print(E("Never\n"), ConsoleColor::LightGreen);
            }
            else if (Type == VMProtectLicenseType::Expiring)
            {
                fstring<char, 128> test{};

                if (TimeLifeInSeconds <= 0)
                    goto ExpiredState;

                auto [Days, Hours, Minutes, Seconds] = TimestampToDHMS(TimeLifeInSeconds);

                if (Days > 0)
                {
                    test.add_num(Days, false);
                    test.add_str(E(" Days "));
                }
                if (Days > 0 || Hours > 0)
                {
                    test.add_num(Hours, false);
                    test.add_str(E(" Hours "));
                }
                if (Days > 0 || Hours > 0 || Minutes > 0)
                {
                    test.add_num(Minutes, false);
                    test.add_str(E(" Minutes "));
                }
                test.add_num(Seconds, false);
                test.add_str(E(" Seconds.\n"));

                text_print(test.get(), ConsoleColor::Yellow);
            }
            /*else
            {
                text_print(reinterpret_cast<const char*>(SerialData.bUserData), ConsoleColor::Yellow);
            }*/

            
            __memcpy(Serial, SerialNumber, 2048);
            return;
        }

        if (SerialNumberState & SERIAL_STATE_FLAG_BAD_HWID)
        {
            text_print(E("\tHWID Changed \n\n"), ConsoleColor::LightRed);
        }
    }
    if (ActivateState == ACTIVATION_NO_CONNECTION)
    {
        if (TryCount == 0)
        {
            TryCount++;
            goto ReTry;
        }

        text_print(E("\tFailed connect to server. Try use VPN\n\n"), ConsoleColor::LightRed);
    }
    //else if (ActivateState == ACTIVATION_ALREADY_USED) {
    //    auto ResetHWID = FC(user32, MessageBoxA, NULL, E("Your HWID has changed! Reset your HWID right now?"), E(""), MB_YESNO);
    //    if (ResetHWID == IDYES) {
    //        if (VMProtectDeactivateLicense(SerialNumber) == ACTIVATION_OK) {
    //            goto ActivateLicense;
    //        }
    //
    //        text_print(E("Key reset limit exceeded. Contact support for help!\n\n"));
    //        goto EnterKey;
    //    }
    //}

    else if (ActivateState == ACTIVATION_EXPIRED) {
        goto ExpiredState;
    }

    goto EnterKey;
ExpiredState:
    text_print(E("\tKey is expired.\n\n"), ConsoleColor::LightRed);
    goto EnterKey;
#else
	FlTimeLeftInSeconds = 86400.f;
#endif // PROD
}

//noinl void check_license2(void* Serial)
//{
//#ifdef PROD
//    text_print(E("\tEnter your key: "));
//
//    char Key[128], SerialNumber[2048];
//    __memzero(Key, sizeof(Key));
//    __memzero(SerialNumber, sizeof(SerialNumber));
//
//    ULONG ReadLen = 0;
//    auto hConsole = FC(kernelbase, GetStdHandle, STD_INPUT_HANDLE);
//    FC(kernel32, FlushConsoleInputBuffer, hConsole);
//    FC(kernel32, ReadConsoleA, hConsole, Key, sizeof(Key), &ReadLen, nullptr);
//    ReadLen -= 2; Key[ReadLen] = 0;
//    text_print("\n");
//
//    const auto ActivateState = VMProtectActivateLicense(Key, SerialNumber, 2048);
//    
//    if (ActivateState == ACTIVATION_OK) {
//        if (VMProtectSetSerialNumber(SerialNumber) == SERIAL_STATE_SUCCESS)
//        {
//            VMProtectSerialNumberData SerialData;
//            __memzero(&SerialData, sizeof(SerialData));
//            VMProtectGetSerialNumberData(&SerialData, sizeof(SerialData));
//    
//            text_print(E("\tLicense successfully verified!\n\n"), ConsoleColor::Green);
//            text_print(E("\tKey expiration date: "), ConsoleColor::Yellow);
//            text_print(reinterpret_cast<const char*>(SerialData.bUserData), ConsoleColor::Yellow);
//            text_print(E("\n\n"));
//
//            text_print(E("\tBuiltin Spoofer:              "), White);
//            text_print(E("Included\n\n"), Green);
//
//            text_print(E("\tPlease wait...\n\n"));
//            text_print(E("\tAfter restarting the computer, launch the game!\n\n"));
//            __memcpy(Serial, SerialNumber, 2048);
//            return;
//        }
//    }
//
//    //else if (ActivateState == ACTIVATION_ALREADY_USED) {
//    //    auto ResetHWID = FC(user32, MessageBoxA, NULL, E("Your HWID has changed! Reset your HWID right now?"), E(""), MB_YESNO);
//    //    if (ResetHWID == IDYES) {
//    //        if (VMProtectDeactivateLicense(SerialNumber) == ACTIVATION_OK) {
//    //            goto ActivateLicense;
//    //        }
//    //
//    //        text_print(E("Key reset limit exceeded. Contact support for help!\n\n"));
//    //        goto EnterKey;
//    //    }
//    //}
//    
//    else if (ActivateState == ACTIVATION_EXPIRED) {
//        text_print(E("\tKey is expired.\n\n"), ConsoleColor::LightRed);
//        return check_license(Serial);
//    }
//    
//    check_license(Serial);
//#endif // PROD
//}