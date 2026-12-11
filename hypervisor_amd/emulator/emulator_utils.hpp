#pragma once

#ifndef DEBUG
inline void DbgPrintRegisters(const VM_GUEST_CONTEXT*) {}
inline void DbgPrintInstruction(const char*, const pb, const u64) {}
#else
inline void DbgPrintRegisters(const VM_GUEST_CONTEXT* GuestContext)
{
    new_ln();

    const auto LocalContext = GuestContext->vm;

    LOG("Rip    %p   Xmm0  %p %p", GuestContext->rip, LocalContext->xmm0.low, LocalContext->xmm0.high);
    LOG("Rax    %p   Xmm1  %p %p", LocalContext->rax, LocalContext->xmm1.low, LocalContext->xmm1.high);
    LOG("Rcx    %p   Xmm2  %p %p", LocalContext->rcx, LocalContext->xmm2.low, LocalContext->xmm2.high);
    LOG("Rdx    %p   Xmm3  %p %p", LocalContext->rdx, LocalContext->xmm3.low, LocalContext->xmm3.high);
    LOG("Rbx    %p   Xmm4  %p %p", LocalContext->rbx, LocalContext->xmm4.low, LocalContext->xmm4.high);
    LOG("Rsp    %p   Xmm5  %p %p", GuestContext->rsp, LocalContext->xmm5.low, LocalContext->xmm5.high);
    LOG("Rbp    %p   Xmm6  %p %p", LocalContext->rbp, LocalContext->xmm6.low, LocalContext->xmm6.high);
    LOG("Rsi    %p   Xmm7  %p %p", LocalContext->rsi, LocalContext->xmm7.low, LocalContext->xmm7.high);
    LOG("Rdi    %p   Xmm8  %p %p", LocalContext->rdi, LocalContext->xmm8.low, LocalContext->xmm8.high);
    LOG("R8     %p   Xmm9  %p %p", LocalContext->r8,  LocalContext->xmm9.low, LocalContext->xmm9.high);
    LOG("R9     %p   Xmm10 %p %p", LocalContext->r9,  LocalContext->xmm10.low, LocalContext->xmm10.high);
    LOG("R10    %p   Xmm11 %p %p", LocalContext->r10, LocalContext->xmm11.low, LocalContext->xmm11.high);
    LOG("R11    %p   Xmm12 %p %p", LocalContext->r11, LocalContext->xmm12.low, LocalContext->xmm12.high);
    LOG("R12    %p   Xmm13 %p %p", LocalContext->r12, LocalContext->xmm13.low, LocalContext->xmm13.high);
    LOG("R13    %p   Xmm14 %p %p", LocalContext->r13, LocalContext->xmm14.low, LocalContext->xmm14.high);
    LOG("R14    %p   Xmm15 %p %p", LocalContext->r14, LocalContext->xmm15.low, LocalContext->xmm15.high);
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
