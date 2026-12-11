auto get_firmware_type()
{
	auto BootType = FirmwareTypeUnknown;
	if (!FC(kernel32, GetFirmwareType, &BootType) || (BootType == FirmwareTypeUnknown)) {
		return FirmwareTypeUnknown;
	}
	
	return BootType;
}

bool is_uefi_firmware(bool& secure_boot)
{
	auto boot_type = get_firmware_type();

	if (boot_type == FirmwareTypeUefi) {
		privilege_mgr(E("SeSystemEnvironmentPrivilege"), true);
		FC(kernel32, GetFirmwareEnvironmentVariableA, E("SecureBoot"), E("{8be4df61-93ca-11d2-aa0d-00e098032b8c}"), &secure_boot, 1);
		return true;
	}

	return false;
}