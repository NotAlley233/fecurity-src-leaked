#include <stl/threading.hpp>

inline u64 GetGuestRip() {
	return _vmx_vmread(VMCS_GUEST_RIP);
}

inline u64 GetGuestCr3() {
	return _vmx_vmread(VMCS_GUEST_CR3);
}

inline void SetGuestRip(const u64 NewRip) {
	_vmx_vmwrite(VMCS_GUEST_RIP, NewRip);
}

inline u32 GetGuestInstructionLength() {
	return _vmx_vmread(VMCS_VMEXIT_INSTRUCTION_LENGTH);
}

inline EPT_POINTER GetEptPointer()
{
	return {
		.Flags = _vmx_vmread(VMCS_CTRL_EPT_POINTER)
	};
}

inline void UpdateEpt(const bool Global = false)
{
	_invept(Global ? INVEPT_ALL_CONTEXT : INVEPT_SINGLE_CONTEXT, Global ? 0 : GetEptPointer().Flags);
}

inline u64 write_pa_atomic64(const u64 PhysAddress, const u64 Val);

inline u64 UpdateEptEntry(const u64 EptEntry, const u64 EptData, const bool Update = false, const bool Global = false)
{
    const auto OldValue = write_pa_atomic64(EptEntry, EptData);

	if (Update)
	{
		UpdateEpt(Global);
	}

	return OldValue;
}

inline void SetMtfHandler(const bool State, FIntelCoreData* CoreState)
{
	if (State)
	{
		auto InterruptibilityState = _vmx_vmread(VMCS_GUEST_INTERRUPTIBILITY_STATE);

		CoreState->InterruptibilityState = InterruptibilityState;

		InterruptibilityState |= GUEST_INTR_STATE_MOV_SS;

		if ((CoreState->InterruptibilityState != InterruptibilityState))
		{
			_vmx_vmwrite(VMCS_GUEST_INTERRUPTIBILITY_STATE, InterruptibilityState);
		}
	}
	else
	{
		_vmx_vmwrite(VMCS_GUEST_INTERRUPTIBILITY_STATE, CoreState->InterruptibilityState);

		CoreState->InterruptibilityState = 0;
	}
	CoreState->MonitorTrapFlag = true;

	VMX_CPU_BASED_CONTROLS CpuCtlRequested{
		.All = static_cast<ULONG32>(_vmx_vmread(CPU_BASED_VM_EXEC_CONTROL))
	};
	CpuCtlRequested.Fields.MonitorTrapFlag = State;
	_vmx_vmwrite(CPU_BASED_VM_EXEC_CONTROL, CpuCtlRequested.All);
}


typedef enum _INTERRUPT_TYPE
{
	INTERRUPT_TYPE_EXTERNAL_INTERRUPT = 0,
	INTERRUPT_TYPE_RESERVED = 1,
	INTERRUPT_TYPE_NMI = 2,
	INTERRUPT_TYPE_HARDWARE_EXCEPTION = 3,
	INTERRUPT_TYPE_SOFTWARE_INTERRUPT = 4,
	INTERRUPT_TYPE_PRIVILEGED_SOFTWARE_INTERRUPT = 5,
	INTERRUPT_TYPE_SOFTWARE_EXCEPTION = 6,
	INTERRUPT_TYPE_OTHER_EVENT = 7
} INTERRUPT_TYPE;

typedef enum _EXCEPTION_VECTORS
{
	EXCEPTION_VECTOR_DIVIDE_ERROR,
	EXCEPTION_VECTOR_DEBUG_BREAKPOINT,
	EXCEPTION_VECTOR_NMI,
	EXCEPTION_VECTOR_BREAKPOINT,
	EXCEPTION_VECTOR_OVERFLOW,
	EXCEPTION_VECTOR_BOUND_RANGE_EXCEEDED,
	EXCEPTION_VECTOR_UNDEFINED_OPCODE,
	EXCEPTION_VECTOR_NO_MATH_COPROCESSOR,
	EXCEPTION_VECTOR_DOUBLE_FAULT,
	EXCEPTION_VECTOR_RESERVED0,
	EXCEPTION_VECTOR_INVALID_TASK_SEGMENT_SELECTOR,
	EXCEPTION_VECTOR_SEGMENT_NOT_PRESENT,
	EXCEPTION_VECTOR_STACK_SEGMENT_FAULT,
	EXCEPTION_VECTOR_GENERAL_PROTECTION_FAULT,
	EXCEPTION_VECTOR_PAGE_FAULT,
	EXCEPTION_VECTOR_RESERVED1,
	EXCEPTION_VECTOR_MATH_FAULT,
	EXCEPTION_VECTOR_ALIGNMENT_CHECK,
	EXCEPTION_VECTOR_MACHINE_CHECK,
	EXCEPTION_VECTOR_SIMD_FLOATING_POINT_NUMERIC_ERROR,
	EXCEPTION_VECTOR_VIRTUAL_EXCEPTION,
	EXCEPTION_VECTOR_RESERVED2,
	EXCEPTION_VECTOR_RESERVED3,
	EXCEPTION_VECTOR_RESERVED4,
	EXCEPTION_VECTOR_RESERVED5,
	EXCEPTION_VECTOR_RESERVED6,
	EXCEPTION_VECTOR_RESERVED7,
	EXCEPTION_VECTOR_RESERVED8,
	EXCEPTION_VECTOR_RESERVED9,
	EXCEPTION_VECTOR_RESERVED10,
	EXCEPTION_VECTOR_RESERVED11,
	EXCEPTION_VECTOR_RESERVED12,

	//
	// NT (Windows) specific exception vectors.
	//
	APC_INTERRUPT = 31,
	DPC_INTERRUPT = 47,
	CLOCK_INTERRUPT = 209,
	IPI_INTERRUPT = 225,
	PMI_INTERRUPT = 254,

} EXCEPTION_VECTORS;

inline void EventInjectInterruption(INTERRUPT_TYPE InterruptionType, EXCEPTION_VECTORS Vector, BOOLEAN DeliverErrorCode, UINT32 ErrorCode)
{
	typedef union _INTERRUPT_INFO
	{
		struct
		{
			UINT32 Vector : 8;
			/* 0=Ext Int, 1=Rsvd, 2=NMI, 3=Exception, 4=Soft INT,
			 * 5=Priv Soft Trap, 6=Unpriv Soft Trap, 7=Other */
			UINT32 InterruptType : 3;
			UINT32 DeliverCode : 1; /* 0=Do not deliver, 1=Deliver */
			UINT32 Reserved : 19;
			UINT32 Valid : 1; /* 0=Not valid, 1=Valid. Must be checked first */
		} Fields;
		UINT32 Flags = 0;
	} INTERRUPT_INFO;

	INTERRUPT_INFO Inject;
	Inject.Fields.Valid = TRUE;
	Inject.Fields.InterruptType = InterruptionType;
	Inject.Fields.Vector = Vector;
	Inject.Fields.DeliverCode = DeliverErrorCode;
	_vmx_vmwrite(VMCS_CTRL_VMENTRY_INTERRUPTION_INFORMATION_FIELD, Inject.Flags);

	if (DeliverErrorCode)
	{
		_vmx_vmwrite(VMCS_CTRL_VMENTRY_EXCEPTION_ERROR_CODE, ErrorCode);
	}
}

typedef union _PAGE_FAULT_ERROR_CODE
{
	UINT32 Flags = 0;
	struct
	{
		UINT32 Present : 1;  // 0 = NotPresent
		UINT32 Write : 1;    // 0 = Read
		UINT32 User : 1;     // 0 = CPL==0
		UINT32 Reserved : 1; //
		UINT32 Fetch : 1;    //
	} Fields;
} PAGE_FAULT_ERROR_CODE, * PPAGE_FAULT_ERROR_CODE;

inline void EventInjectPageFault(UINT64 PageFaultAddress)
{
	PAGE_FAULT_ERROR_CODE ErrorCode { 0 };

	//
	// Write the page-fault address
	//
	_writecr2(PageFaultAddress);

	//
	// Make the error code
	//
	ErrorCode.Fields.Fetch = 0;
	ErrorCode.Fields.Present = 0;
	ErrorCode.Fields.Reserved = 0;
	ErrorCode.Fields.User = 0;
	ErrorCode.Fields.Write = 0;

	//
	// Error code is from PAGE_FAULT_ERROR_CODE structure
	//
	EventInjectInterruption(INTERRUPT_TYPE_HARDWARE_EXCEPTION, EXCEPTION_VECTOR_PAGE_FAULT, TRUE, ErrorCode.Flags);
}

inline interruptibility_state_t get_guest_interruptibility_state() {
	return {
		.flags = static_cast<uint32_t>(_vmx_vmread(GUEST_INTERRUPTIBILITY_INFO))
	};
}

inline void set_guest_interruptibility_state(const interruptibility_state_t& InterruptibilityState) {
	_vmx_vmwrite(GUEST_INTERRUPTIBILITY_INFO, InterruptibilityState.flags);
}