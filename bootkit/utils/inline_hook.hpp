class shithook
{
	std::array<u8, 14> HookData{}, CodeData{};
public:
	pb hook_addr = nullptr;

	constexpr shithook() = default;

	void install_hook(auto org, auto hook)
	{
		hook_addr = (pb)org;

		auto hook_ptr = (pv)hook;
		std::array<u8, 14> data{ 0xff, 0x25, 0x0, 0x0, 0x0, 0x0 };
		_movsb(&data[6], &hook_ptr, 8);

		_movsb(HookData.data(), data.data(), data.size());
		_movsb(CodeData.data(), hook_addr, CodeData.size());
	
		set_state(true);
	}

	void set_state(bool state) {
		_movsb(hook_addr, state ? HookData.data() : CodeData.data(), 14);
	}

	void set_state(bool state, auto customMemCpy) {
		if(hook_addr)
		{
			customMemCpy(hook_addr, state ? HookData.data() : CodeData.data(), 14);
		}
	}

	template<typename Ret = u64, typename... Args>
	Ret call_org(Args... Vars) {
		typedef Ret(__fastcall* OrgFnT)(...);
		return ((OrgFnT)hook_addr)(Vars...);
	}
};

