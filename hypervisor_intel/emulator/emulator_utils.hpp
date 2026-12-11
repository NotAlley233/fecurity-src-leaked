#pragma once

#ifndef DEBUG
inline void DbgPrintRegisters(const VM_GUEST_CONTEXT*) {}
inline void DbgPrintInstruction(const char*, const pb, const u64) {}
#else
inline void DbgPrintRegisters(const VM_GUEST_CONTEXT* GuestContext)
{
    new_ln();

    const auto LocalContext = GuestContext->vm;
    const auto XmmContext = GuestContext->xmm;

    LOG("Rip    %p   Xmm0  %p %p", GuestContext->rip, LocalContext->xmm0.low, LocalContext->xmm0.high);
    LOG("Rax    %p   Xmm1  %p %p", LocalContext->rax, LocalContext->xmm1.low, LocalContext->xmm1.high);
    LOG("Rcx    %p   Xmm2  %p %p", LocalContext->rcx, LocalContext->xmm2.low, LocalContext->xmm2.high);
    LOG("Rdx    %p   Xmm3  %p %p", LocalContext->rdx, LocalContext->xmm3.low, LocalContext->xmm3.high);
    LOG("Rbx    %p   Xmm4  %p %p", LocalContext->rbx, LocalContext->xmm4.low, LocalContext->xmm4.high);
    LOG("Rsp    %p   Xmm5  %p %p", GuestContext->rsp, LocalContext->xmm5.low, LocalContext->xmm5.high);
    LOG("Rbp    %p   Xmm6  %p %p", LocalContext->rbp, XmmContext->_6.low, XmmContext->_6.high);
    LOG("Rsi    %p   Xmm7  %p %p", LocalContext->rsi, XmmContext->_7.low, XmmContext->_7.high);
    LOG("Rdi    %p   Xmm8  %p %p", LocalContext->rdi, XmmContext->_8.low, XmmContext->_8.high);
    LOG("R8     %p   Xmm9  %p %p", LocalContext->r8,  XmmContext->_9.low, XmmContext->_9.high);
    LOG("R9     %p   Xmm10 %p %p", LocalContext->r9,  XmmContext->_10.low, XmmContext->_10.high);
    LOG("R10    %p   Xmm11 %p %p", LocalContext->r10, XmmContext->_11.low, XmmContext->_11.high);
    LOG("R11    %p   Xmm12 %p %p", LocalContext->r11, XmmContext->_12.low, XmmContext->_12.high);
    LOG("R12    %p   Xmm13 %p %p", LocalContext->r12, XmmContext->_13.low, XmmContext->_13.high);
    LOG("R13    %p   Xmm14 %p %p", LocalContext->r13, XmmContext->_14.low, XmmContext->_14.high);
    LOG("R14    %p   Xmm15 %p %p", LocalContext->r14, XmmContext->_15.low, XmmContext->_15.high);
    LOG("R15    %p", LocalContext->r15);
    LOG("EFlags %p", GuestContext->r_flags);

    new_ln();
}

inline void DbgPrintInstruction(const char* PreviewText, const pb Instruction, const u64 InstructionLength)
{
    char format_instr[] = "%s %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X";
    format_instr[2 + InstructionLength * 5] = '\0';
    LOG(format_instr,
        PreviewText,
        Instruction[0],
        Instruction[1],
        Instruction[2],
        Instruction[3],
        Instruction[4],
        Instruction[5],
        Instruction[6],
        Instruction[7],
        Instruction[8],
        Instruction[9],
        Instruction[10],
        Instruction[11],
        Instruction[12],
        Instruction[13],
        Instruction[14]);
    new_ln();
}


#endif
