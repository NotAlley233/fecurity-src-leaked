#pragma once

#define INCLUDE_APPLICATION_RESOURCES
#define INCLUDE_APPLICATION_RESOURCES_CHECKSUM
#define INCLUDE_APPLICATION_RESOURCES_UTILS
#include "../../headers/application_resources.hpp"

//#define INCLUDE_APPLICATION_RESOURCES
//#define INCLUDE_APPLICATION_RESOURCES_CHECKSUM
//
//#include <iostream>
//#include <crypto/joaat.hpp>
//
//struct FApplicationResource
//{
//    fecurity::stl::crypto::joaat_t UniqueID;
//    uint32_t Size;
//
//    _NODISCARD FApplicationResource* GetNext() const;
//    _NODISCARD void* GetBuffer() const;
//    _NODISCARD uint32_t GetSize() const;
//    _NODISCARD uint32_t GetChecksum() const;
//
//    static FApplicationResource* GetFromBaseAddress(const void* BaseAddress, bool IsLoaded);
//    static int GetDeltaFromEntryPoint(const void* BaseAddress, bool IsLoaded);
//
//    FApplicationResource* Find(Fecurity::Crypto::FJoatt AssetUniqueID);
//};

class FApplicationResourceManager
{
protected:
    void* BaseAddress = nullptr;
    FApplicationResource* ApplicationResource = nullptr;
public:
    
    virtual void Load(const void* InputData)
    {
        BaseAddress = const_cast<void*>(InputData);
        ApplicationResource = FApplicationResource::GetFromBaseAddress(InputData, true);
    }

    virtual ~FApplicationResourceManager()
    {
        free(ApplicationResource);
    }

    _NODISCARD FApplicationResource* GetHeader() const;

    void InsertNewFile(std::vector<uint8_t>& File, uint32_t FileUniqueId, const void* Buffer, uint32_t FileSize);
    bool Insert(const Fecurity::Crypto::FJoatt FileUniqueId, const void* Buffer, size_t BufferSize);
    void RebuildApplicationTableRuntime(const FApplicationResource* Result);

    virtual bool IsLoaded() { return true; }
    virtual void Init() {}
    _NODISCARD virtual std::vector<uint8_t> GetFile() const;
    virtual bool UpdateFile(const std::vector<uint8_t>& Data) { return true; }
};

class FApplicationResourceManagerWithSaving : public FApplicationResourceManager
{
public:
    bool UpdateFile(const std::vector<uint8_t>& Data) override;
};

template <class ResourceManagerBase = FApplicationResourceManager>
inline ResourceManagerBase GetApplicationResourceManager(const void* Data)
{
    ResourceManagerBase Result;
    Result.Load(Data);
    Result.Init();
    return Result;
}

class FApplicationResourceManagerRuntime final : public FApplicationResourceManagerWithSaving
{
public:
    std::vector<uint8_t>* FileBuffer;

    void Load(const void* InputData) override
    {
        FileBuffer = static_cast<std::vector<uint8_t>*>(const_cast<void*>(InputData));
        BaseAddress = FileBuffer->data();
        ApplicationResource = FApplicationResource::GetFromBaseAddress(FileBuffer->data(), false);
    }

    _NODISCARD std::vector<uint8_t> GetFile() const override
    {
        return *FileBuffer;
    }

    bool UpdateFile(const std::vector<uint8_t>& Data) override
    {
        *FileBuffer = Data;
        return true;
    }
};