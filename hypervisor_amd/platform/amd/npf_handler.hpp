#pragma once

inline void DbgPrintInstruction(u64 Address, const pb Instruction, const u64 InstructionLength)
{
    char format_instr[] = "%p %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X";
    format_instr[2 + InstructionLength * 5] = '\0';
    LOG(format_instr,
        Address,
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
}

noinl bool HandleNptFault(const FAmdCoreData* CoreData, Svm::Vmcb* Vmcb)
{
    const u64 CurrentDirBase = Vmcb->NestedPageTableCr3();
    const u64 GuestPageFrameNumber = Vmcb->ControlArea.ExitInfo2 >> PAGE_SHIFT;

    //NptLock.Wait();

    //trace_fmt("GPAFN %p", GuestPageFrameNumber);

    for (auto& Entry : NptEntryTable)
    {
        if (Entry.ShadowDirBase == CurrentDirBase)
        {
            //LOG("vis");
            UpdateNpt(Entry.VisibleDirBase);
            return true;
        }

        for (FShadowPageNpt* Link = Entry.LinkedPage; Link; Link = Link->Next)
        {
            if (Link->GetGuestPageFrameNumber() == GuestPageFrameNumber)
            {
                Vmcb->ControlArea.InterruptShadow.layout.InterruptShadow = true;
                Vmcb->ControlArea.InterruptShadow.layout.GuestInterruptMask = false;
                Vmcb->ControlArea.VmcbCleanBits.reset(INTERCEPTS_VMCLEAN_BIT);

                //LOG("shadow");
                UpdateNpt(Entry.ShadowDirBase);
                return true;
            }
        }

        /*if(CoreData->NextInstructionRip() == 0)
        {
            static int Counter = 5;
            if(Counter > 0)
            {
                Counter--;

                uint8_t Instruction[0x10];

                if (read_guest_va_arr(Vmcb->Cr3(), Vmcb->Rip(), &Instruction[0], 0x10))
                {
                    ZydisDecodedInstruction instr{};
                    ZydisDecodedOperand ops[ZYDIS_MAX_OPERAND_COUNT]{};
                    ZydisDecoder Decoder;
                    ZydisDecoderInit(&Decoder, ZYDIS_MACHINE_MODE_LONG_64, ZYDIS_STACK_WIDTH_64);
                    ZydisDecoderDecodeFull(&Decoder, &Instruction[0], 0X10, &instr, ops, ZYDIS_MAX_OPERAND_COUNT, 0);
                    DbgPrintInstruction("NRIP:", Instruction, 12);
                }
            }
        }*/
    }

    //LOG("%p", Vmcb->Rip());

    //if (CoreData->NextInstructionRip() == 0)
    //{
    //    uint8_t Instruction[0x10];

    //    if (read_guest_va_arr(Vmcb->Cr3(), Vmcb->Rip(), &Instruction[0], 0x10))
    //    {
    //        /*ZydisDecodedInstruction instr{};
    //        ZydisDecodedOperand ops[ZYDIS_MAX_OPERAND_COUNT]{};
    //        ZydisDecoder Decoder;
    //        ZydisDecoderInit(&Decoder, ZYDIS_MACHINE_MODE_LONG_64, ZYDIS_STACK_WIDTH_64);
    //        ZydisDecoderDecodeFull(&Decoder, &Instruction[0], 0X10, &instr, ops, ZYDIS_MAX_OPERAND_COUNT, 0);*/
    //        DbgPrintInstruction(Vmcb->Rip(), Instruction, 15);
    //    }
    //    else
    //    {
    //        LOG("%p read failed", Vmcb->Rip());
    //    }
    //}

    return false;
}

noinl bool HandleSingleStep(const FAmdCoreData* CoreData, Svm::Vmcb* Vmcb)
{
    const u64 CurrentDirBase = Vmcb->NestedPageTableCr3();
    //const u64 GuestPageFrameNumber = Vmcb->ControlArea.ExitInfo2 >> PAGE_SHIFT;

    NptLock.Wait();

    for (const auto& Entry : NptEntryTable)  // NOLINT(readability-use-anyofallof)
    {
        if (Entry.ShadowDirBase == CurrentDirBase)
        {
            trace_fmt("Trap Flag %p", CoreData->Rip);


            UpdateNpt(Entry.VisibleDirBase);


            if ((Vmcb->RFlags() & 0x200000000000000) == 0)
            {
                Vmcb->RFlags() &= ~0x100;
                return true;
            }
            return false;
        }
    }

    return false;
}