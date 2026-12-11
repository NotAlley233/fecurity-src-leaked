#pragma once

inl bool HyperVisorInitState = false;
inl bool HyperVisorProtection = false;
inl std::pair<u64, u64> AllowedAccessRange{ 0, 0 };

template<bool CanUseWithoutProtection>
bool IsInAllowedAccessRange(const u64 Address);

template<>
inl bool IsInAllowedAccessRange<true>(const u64 Address)
{
    if (!HyperVisorProtection)
        return true;

    return Address >= AllowedAccessRange.first && Address < AllowedAccessRange.second;
}

template<>
inl bool IsInAllowedAccessRange<false>(const u64 Address)
{
    return Address >= AllowedAccessRange.first && Address < AllowedAccessRange.second;
}


inl std::pair<u64, u64> ExecuteRange{ 0, 0 };

inl bool IsInAllowedExecuteRange(const u64 Address)
{
    return Address >= ExecuteRange.first && Address < ExecuteRange.second;
}
