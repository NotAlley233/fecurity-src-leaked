#include "vmp/VMProtectSDK.h"

noinl void CheckLicense(void* Serial)
{
    EnterKey:
    TextPrint(E("Enter your key: "));

    char Key[128], SerialNumber[2048]; ULONG ReadLen = 0;

    MemZero(Key, sizeof(Key));
    MemZero(SerialNumber, sizeof(SerialNumber));

    auto hConsole = FC(kernelbase, GetStdHandle, STD_INPUT_HANDLE);
    FC(kernel32, FlushConsoleInputBuffer, hConsole);
    FC(kernel32, ReadConsoleA, hConsole, Key, sizeof(Key), &ReadLen, nullptr);
    ReadLen -= 2; Key[ReadLen] = 0;

    TextPrint("\n");

    ActivateLicense:
    auto ActivateState = VMProtectActivateLicense(Key, SerialNumber, 2048);

    dp(ActivateState);

    if (ActivateState == ACTIVATION_OK)
    {
        auto SerialNumberState = VMProtectSetSerialNumber(SerialNumber);

        if (SerialNumberState == SERIAL_STATE_SUCCESS)
        {
            VMProtectSerialNumberData SerialData; MemZero(&SerialData, sizeof(SerialData));
            VMProtectGetSerialNumberData(&SerialData, sizeof(SerialData));

            TextPrint(E("License successfully verified!\n\n"), 10);
            TextPrint(E("Key expiration date: "));
            TextPrint(E("%s\n\n"), 7, SerialData.bUserData);

            MemCpy(Serial, SerialNumber, 2048); return;
        }

    }
    else if (ActivateState == ACTIVATION_ALREADY_USED)
    {
        auto ResetHWID = FC(user32, MessageBoxA, NULL, E("Your HWID has changed! Reset your HWID right now?"), E(""), MB_YESNO);

        if (ResetHWID == IDYES)
        {
            auto DeactivateState = VMProtectDeactivateLicense(SerialNumber);

            dp(DeactivateState);

            if (VMProtectDeactivateLicense(SerialNumber) == ACTIVATION_OK)
            {
                goto ActivateLicense;
            }

            TextPrint(E("Key reset limit exceeded. Contact support for help!\n\n"), COLOR_DARK_RED);

            goto EnterKey;
        }
    }
    else if (ActivateState == ACTIVATION_EXPIRED)
    {
        TextPrint(E("Key is expired.\n\n"), COLOR_DARK_RED);
        goto EnterKey;
    }

    goto EnterKey;
}