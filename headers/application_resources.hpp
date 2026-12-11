#pragma once

#ifdef INCLUDE_APPLICATION_RESOURCES
#include <crypto/joaat.hpp>
#ifdef INCLUDE_APPLICATION_RESOURCES_CHECKSUM
#include <hash/murmur2.hpp>
#endif
struct FApplicationResource
{
	fecurity::stl::crypto::joaat_t UniqueID;
	uint32_t Size;

	FApplicationResource* GetNext() const
	{
		if (!Size)
			return nullptr;

		return reinterpret_cast<FApplicationResource*>(
			reinterpret_cast<uint8_t*>(
				const_cast<FApplicationResource*>(this)) + Size + sizeof(FApplicationResource));
	}

	void* GetBuffer() const
	{
		return reinterpret_cast<uint8_t*>(const_cast<FApplicationResource*>(this)) + sizeof(FApplicationResource);
	}

	uint32_t GetSize() const
	{
		return Size;
	}

	int GetFilesNum() const
	{
		int Result = 0;
		for (auto It = this; It && It->UniqueID; It = It->GetNext())
			Result++;
		return Result;
	}

	FApplicationResource* Find(Fecurity::Crypto::FJoatt AssetUniqueID)
	{
		for (auto It = this; It && It->UniqueID; It = It->GetNext())
		{
			if (It->UniqueID == AssetUniqueID)
				return It;
		}
		return nullptr;
	}

#ifdef INCLUDE_APPLICATION_RESOURCES_UTILS
	static FApplicationResource* GetFromBaseAddress(const void* BaseAddress, bool IsLoaded);
	static int GetDeltaFromEntryPoint(const void* BaseAddress, bool IsLoaded);
#endif
#ifdef INCLUDE_APPLICATION_RESOURCES_CHECKSUM

	uint32_t GetChecksum() const
	{
		return Hash::Murmur2A(GetBuffer(), Size, UniqueID);
	}
#endif
};
#endif