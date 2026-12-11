#pragma once

#ifndef PLATFORM_AMD_NESTING_PAGE_TABLE_HEADER_HPP
#define PLATFORM_AMD_NESTING_PAGE_TABLE_HEADER_HPP

typedef struct _QUERY_NPT
{
	u64 page_size = 0;

	ULONG64 PEPML4E = 0;
	ULONG64 PEPDPTE = 0;
	ULONG64 PEPDE = 0;
	ULONG64 PEPTE = 0;

	PTE EPML4E = PTE{ .value = 0 };
	PTE EPDPTE = PTE{ .value = 0 };
	PTE EPDE = PTE{ .value = 0 };
	PTE EPTE = PTE{ .value = 0 };
} QUERY_NPT, * PQUERY_NPT;

struct NestedPageFaultInfo1
{
	union
	{
		uint64_t as_uint64;
		struct
		{
			uint64_t valid : 1;                   // [0]
			uint64_t write : 1;                   // [1]
			uint64_t user : 1;                    // [2]
			uint64_t reserved : 1;                // [3]
			uint64_t execute : 1;                 // [4]
			uint64_t reserved2 : 27;              // [5:31]
			uint64_t guestphysicaladdress : 1;    // [32]
			uint64_t guestpagetables : 1;         // [33]
		} fields;
	};
};

#define NP_VMCLEAN_BIT				4
#define TPR_VMCLEAN_BIT				3
#define INTERCEPTS_VMCLEAN_BIT		0



#endif