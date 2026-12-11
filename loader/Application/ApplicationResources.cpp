#include <Windows.h>
#include <vector>
#include <hash/murmur2.hpp>
#include <crypto/joaat.hpp>
#include "PEHeader.hpp"

#define INCLUDE_APPLICATION_RESOURCES
#define INCLUDE_APPLICATION_RESOURCES_CHECKSUM
#define INCLUDE_APPLICATION_RESOURCES_UTILS
#include "../../headers/application_resources.hpp"
#include "ApplicationResources.hpp"

namespace ApplicationResourceManager
{
    FApplicationResource* CreateResources(std::vector<uint8_t>& File)
    {
        File.resize(File.size() + sizeof(uint64_t) + sizeof(FApplicationResource), 0);

        const auto PeData = Pe::Pe<Pe::Arch::x64>(Pe::ImgType::file, File.data());
        const auto Section = PeData.sections().last();

        *const_cast<DWORD*>(&Section->Misc.VirtualSize) += sizeof(uint64_t) + sizeof(FApplicationResource);
        *const_cast<DWORD*>(&Section->SizeOfRawData) += sizeof(uint64_t) + sizeof(FApplicationResource);
        *const_cast<DWORD*>(&PeData.headers().opt()->SizeOfImage) += sizeof(uint64_t) + sizeof(FApplicationResource);

        const auto Data = File.data() + Section->PointerToRawData + (Section->SizeOfRawData - sizeof(uint64_t) - sizeof(FApplicationResource));
        *reinterpret_cast<uint64_t*>(Data) = 0xFEC0DA7A03C70FF;
        const auto Resource = reinterpret_cast<FApplicationResource*>(Data + sizeof(uint64_t));
        Resource->UniqueID = 0;
        Resource->Size = 0;
        return Resource;
    }

    uint32_t CalculateSizeExceptFileId(const FApplicationResource* It, uint32_t FileId)
    {
        do
        {
            if (It->UniqueID == FileId)
                return It->Size;

            It = It->GetNext();

        } while (It);

        return 0;
    }

    uint32_t SumResources(const FApplicationResource* It)
    {
        uint32_t Result = 0;
        for (; It; It = It->GetNext())
        {
            Result += It->GetSize();
        }
        return Result;
    }

    FApplicationResource* RebuildTableAndGetEnd(FApplicationResource* Resources, uint32_t SkipUniqueId)
    {
        if (!Resources->Size)
            return Resources;

        std::vector<std::vector<uint8_t>> ResourcesCached{};
        for (auto It = Resources; It && It->UniqueID; It = It->GetNext())
        {
            if (It->UniqueID == SkipUniqueId)
                continue;

            std::vector<uint8_t> Item{};
            Item.resize(sizeof(FApplicationResource) + It->GetSize(), 0);
            std::memcpy(Item.data(), It, It->GetSize() + sizeof(FApplicationResource));
            ResourcesCached.push_back(Item);
        }

        auto Last = Resources;
        do
        {
            Last = Last->GetNext();
        } while (Last->Size);

        std::memset(Resources, 0, reinterpret_cast<uint8_t*>(Last) - reinterpret_cast<uint8_t*>(Resources) + sizeof(FApplicationResource));

        for (auto Item : ResourcesCached)
        {
            std::memcpy(Resources, Item.data(), Item.size());
            Resources = Resources->GetNext();
        }

        return Resources;
    }

    FApplicationResource* FindResourceInFile(std::vector<uint8_t>& File)
    {
        const auto PeData = Pe::Pe<Pe::Arch::x64>(Pe::ImgType::file, File.data());
        const auto Section = PeData.sections().last();
        auto Data = File.data() + Section->PointerToRawData;
        const auto DataEnd = Data + Section->SizeOfRawData - sizeof(uint64_t);

        FApplicationResource* ResourcesIt = nullptr;
        while (Data < DataEnd)
        {
            Data += sizeof(uint64_t);
            if (*reinterpret_cast<uint64_t*>(Data) == 0xFEC0DA7A03C70FF)
            {
                ResourcesIt = reinterpret_cast<FApplicationResource*>(&Data[sizeof(uint64_t)]);
                break;
            }
        }
        return ResourcesIt;
    }
}


FApplicationResource* FApplicationResourceManager::GetHeader() const
{
    return ApplicationResource;
}

bool FApplicationResourceManagerWithSaving::UpdateFile(const std::vector<uint8_t>& Data)
{
#ifdef APPLICATION_RESOURCE_USER_MODE_USE_WIN_API
    wchar_t FilePath[256]{};
    GetModuleFileNameW(static_cast<HMODULE>(BaseAddress), FilePath, std::size(FilePath));
    HANDLE hFile = CreateFileW(FilePath, DELETE, FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, 0);
    if (hFile == INVALID_HANDLE_VALUE)
        return false;

    union
    {
        FILE_RENAME_INFO FRI;
        uint8_t Padding[64];
    } Info{};
    ZeroMemory(Info.Padding, 64);
    // ReSharper disable once CppAssignedValueIsNeverUsed
    Info.FRI.ReplaceIfExists = TRUE;
    Info.FRI.RootDirectory = nullptr;
    Info.FRI.FileNameLength = 2 * sizeof(WCHAR);
    Info.FRI.FileName[0] = L':';
    Info.FRI.FileName[1] = L'~';

    const auto ReturnInfo = SetFileInformationByHandle(hFile, FileRenameInfo, &Info.FRI, sizeof Info);

    CloseHandle(hFile);

    if (ReturnInfo)
    {
        hFile = CreateFileW(FilePath, DELETE, FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (hFile == INVALID_HANDLE_VALUE)
            return false;

        FILE_DISPOSITION_INFO FDI = { TRUE };
        SetFileInformationByHandle(hFile, FileDispositionInfo, &FDI, sizeof(FDI));
        CloseHandle(hFile);
    }

    hFile = CreateFileW(FilePath, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (!hFile)
        return false;

    DWORD NumBytesWritten = 0;
    // ReSharper disable once CppRedundantCastExpression
    WriteFile(hFile, Data.data(), static_cast<DWORD>(Data.size()), &NumBytesWritten, nullptr);
    CloseHandle(hFile);
    return true;
#else
    return false;
#endif
}

void FApplicationResourceManager::InsertNewFile(
    std::vector<uint8_t>& File,
    uint32_t FileUniqueId,
    const void* Buffer,
    uint32_t FileSize)
{
    using namespace ApplicationResourceManager;

    auto ResourceList = FindResourceInFile(File);
    if (!ResourceList)
        ResourceList = CreateResources(File);

    const uint32_t SizeSaved = SumResources(ResourceList);
    const uint32_t OldFileSize = CalculateSizeExceptFileId(ResourceList, FileUniqueId);
    uint32_t AddFileSize = 0;

    if (OldFileSize > 0 && FileSize > OldFileSize)
    {
        AddFileSize = FileSize - OldFileSize;
    }
    else if (!OldFileSize)
    {
        AddFileSize = FileSize + sizeof(FApplicationResource);
    }

    File.resize(File.size() + AddFileSize, 0);

    const auto PeData = Pe::Pe<Pe::Arch::x64>(Pe::ImgType::file, File.data());
    const auto Section = PeData.sections().last();
    *const_cast<DWORD*>(&Section->Misc.VirtualSize) += AddFileSize;
    *const_cast<DWORD*>(&Section->SizeOfRawData) += AddFileSize;
    *const_cast<DWORD*>(&PeData.headers().opt()->SizeOfImage) += AddFileSize;

    ResourceList = FindResourceInFile(File);
    const auto ResourcesIt = RebuildTableAndGetEnd(ResourceList, FileUniqueId);
    ResourcesIt->Size = FileSize;
    ResourcesIt->UniqueID = FileUniqueId;
    memcpy(ResourcesIt->GetBuffer(), Buffer, FileSize);
    ZeroMemory(ResourcesIt->GetNext(), sizeof(FApplicationResource));

    RebuildApplicationTableRuntime(ResourceList);

    const uint32_t SizeCurrent = SumResources(FindResourceInFile(File));
    if (SizeCurrent < SizeSaved)
    {
        auto Delta = SizeSaved - SizeCurrent;
        File.erase(File.end() - Delta, File.end());
        *const_cast<DWORD*>(&Section->Misc.VirtualSize) -= Delta;
        *const_cast<DWORD*>(&Section->SizeOfRawData) -= Delta;
        *const_cast<DWORD*>(&PeData.headers().opt()->SizeOfImage) -= Delta;
    }
}

std::vector<uint8_t> FApplicationResourceManager::GetFile() const
{
#ifdef APPLICATION_RESOURCE_USER_MODE_USE_WIN_API
    wchar_t FilePath[256]{};
    GetModuleFileNameW(static_cast<HMODULE>(BaseAddress), FilePath, std::size(FilePath));
    const auto FileHandle = CreateFileW(FilePath, GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (FileHandle == INVALID_HANDLE_VALUE)
        return std::vector<uint8_t>{};
    auto File = std::vector<uint8_t>(GetFileSize(FileHandle, nullptr), 0);
    DWORD NumberBytesRead = 0;
    // ReSharper disable once CppRedundantCastExpression
    if (!ReadFile(FileHandle, File.data(), static_cast<DWORD>(File.size()), &NumberBytesRead, nullptr))
    {
        CloseHandle(FileHandle);
        return std::vector<uint8_t>{};
    }
    CloseHandle(FileHandle);
    return File;
#else
    return std::vector<uint8_t>{};
#endif
}

bool FApplicationResourceManager::Insert(const Fecurity::Crypto::FJoatt FileUniqueId, const void* Buffer, size_t BufferSize)
{
    for (auto It = ApplicationResource; It; It = It->GetNext())
    {
        if (It->UniqueID == FileUniqueId)
        {
            if (It->GetChecksum() ==
                Hash::Murmur2A(Buffer, BufferSize, FileUniqueId))
            {
                return true;
            }

            break;
        }
    }

    auto File = GetFile();
    if (File.empty())
        return false;
    InsertNewFile(File, FileUniqueId, Buffer, static_cast<uint32_t>(BufferSize));
    return UpdateFile(File);
}

void FApplicationResourceManager::RebuildApplicationTableRuntime(const FApplicationResource* Result)
{
    auto Capacity = sizeof(FApplicationResource) * 2;
    auto Buffer = malloc(Capacity);
    uintptr_t Delta = 0;
    do
    {
        Capacity += Result->GetSize();
        Buffer = realloc(Buffer, Capacity);
        auto Iterator = reinterpret_cast<FApplicationResource*>(static_cast<uint8_t*>(Buffer) + Delta);
        std::memcpy(Iterator, Result, Result->GetSize() + sizeof(FApplicationResource));
        Result = Result->GetNext();
        Iterator = Iterator->GetNext();
        Iterator->Size = 0;
        Iterator->UniqueID = 0;
        Delta = reinterpret_cast<uintptr_t>(Iterator) - reinterpret_cast<uintptr_t>(Buffer);
    } while (Result->Size);

    const auto Cached = ApplicationResource;

    ApplicationResource = static_cast<FApplicationResource*>(Buffer);

    if (Cached)
    {
        free(Cached);
    }
}


int FApplicationResource::GetDeltaFromEntryPoint(const void* BaseAddress, bool IsLoaded)
{
    const auto PeData = Pe::Pe<Pe::Arch::x64>(Pe::ImgType::module, BaseAddress);
    const auto Section = PeData.sections().last();
    auto Data = static_cast<uint8_t*>(const_cast<void*>(BaseAddress)) + (IsLoaded ? Section->VirtualAddress : Section->PointerToRawData);
    const auto DataEnd = Data + Section->SizeOfRawData - sizeof(uint64_t);
    auto Brute = Data;
    while (Brute < DataEnd)
    {
        Brute++;
        if (*reinterpret_cast<uint64_t*>(Brute) == 0xFEC0DA7A03C70FF)
        {
            const auto DeltaFromSection = static_cast<DWORD>(&Brute[8] - &Data[0]);
            return (Section->VirtualAddress + DeltaFromSection) - PeData.headers().opt()->AddressOfEntryPoint;
        }
    }
    return 0;
}

FApplicationResource* FApplicationResource::GetFromBaseAddress(const void* BaseAddress, bool IsLoaded)
{
    const auto PeData = Pe::Pe<Pe::Arch::x64>(Pe::ImgType::module, BaseAddress);
    const auto Section = PeData.sections().last();
    auto Data = static_cast<uint8_t*>(const_cast<void*>(BaseAddress)) + (IsLoaded ? Section->VirtualAddress : Section->PointerToRawData);
    const auto DataEnd = Data + Section->SizeOfRawData - sizeof(uint64_t);
    const FApplicationResource* Result = nullptr;
    while (Data < DataEnd)
    {
        Data++;
        if (*reinterpret_cast<uint64_t*>(Data) == 0xFEC0DA7A03C70FF)
        {
            Result = reinterpret_cast<FApplicationResource*>(&Data[8]);
            break;
        }
    }
    if (!Result || !Result->Size)
    {
        auto Ret = static_cast<FApplicationResource*>(malloc(sizeof(FApplicationResource)));
        Ret->UniqueID = 0;
        Ret->Size = 0;
        return Ret;
    }
    auto Capacity = sizeof(FApplicationResource) * 2;
    auto Buffer = malloc(Capacity);
    uintptr_t Delta = 0;
    do
    {
        Capacity += Result->GetSize();
        Buffer = realloc(Buffer, Capacity);
        auto Iterator = reinterpret_cast<FApplicationResource*>(static_cast<uint8_t*>(Buffer) + Delta);
        std::memcpy(Iterator, Result, Result->GetSize() + sizeof(FApplicationResource));
        Result = Result->GetNext();
        Iterator = Iterator->GetNext();
        Iterator->Size = 0;
        Iterator->UniqueID = 0;
        Delta = reinterpret_cast<uintptr_t>(Iterator) - reinterpret_cast<uintptr_t>(Buffer);
    } while (Result->Size);
    return static_cast<FApplicationResource*>(Buffer);
}
