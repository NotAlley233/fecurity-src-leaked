#pragma once

extern "C" u64 u_test_8_sp(u64 r_flags, u8 * ptr, u8 value);
extern "C" u64 u_test_16_sp(u64 r_flags, u16 * ptr, u16 value);
extern "C" u64 u_test_32_sp(u64 r_flags, u32 * ptr, u32 value);
extern "C" u64 u_test_64_sp(u64 r_flags, u64 * ptr, u64 value);

extern "C" u64 u_test_8_dp(u64 r_flags, u8 * ptr, u8 value);
extern "C" u64 u_test_16_dp(u64 r_flags, u16 * ptr, u16 value);
extern "C" u64 u_test_32_dp(u64 r_flags, u32 * ptr, u32 value);
extern "C" u64 u_test_64_dp(u64 r_flags, u64 * ptr, u64 value);

noinl bool zy_emu_test(FEmulatorContext* ctx)
{
    const auto& op_0 = *ctx->GetOperand(0);
    const auto& op_1 = *ctx->GetOperand(1);

    const auto context = ctx->cpu_ctx;

    if (op_0.type == ZYDIS_OPERAND_TYPE_MEMORY && op_1.type == ZYDIS_OPERAND_TYPE_REGISTER)
    {
        auto [left, left_handled] = ctx->ReadOperand(&op_0);
        if (!left_handled)
            return false;

        auto [reg_value, right_handled] = ctx->ReadOperand(&op_1);
        if (!right_handled)
            return false;

        switch (ZydisRegisterGetClass(op_1.reg.value))
        {
        case ZYDIS_REGCLASS_GPR64:
            context->r_flags = u_test_64_sp(context->r_flags, &left._u64, reg_value._u64);
            break;
        case ZYDIS_REGCLASS_GPR32:
            context->r_flags = u_test_32_sp(context->r_flags, &left._u32, reg_value._u32);
            break;
        case ZYDIS_REGCLASS_GPR16:
            context->r_flags = u_test_16_sp(context->r_flags, &left._u16, reg_value._u16);
            break;
        case ZYDIS_REGCLASS_GPR8:
            context->r_flags = u_test_8_sp(context->r_flags, &left._u8, reg_value._u8);
            break;
        default:
            return false;
        }
    }
    else if (op_1.type == ZYDIS_OPERAND_TYPE_MEMORY && op_0.type == ZYDIS_OPERAND_TYPE_REGISTER)
    {
        auto [reg_value, left_handled] = ctx->ReadOperand(&op_0);
        if (!left_handled)
            return false;

        auto [right, right_handled] = ctx->ReadOperand(&op_1);
        if (!right_handled)
            return false;

        switch (ZydisRegisterGetClass(op_0.reg.value))
        {
        case ZYDIS_REGCLASS_GPR64:
            context->r_flags = u_test_64_dp(context->r_flags, &right._u64, reg_value._u64);
            break;
        case ZYDIS_REGCLASS_GPR32:
            context->r_flags = u_test_32_dp(context->r_flags, &right._u32, reg_value._u32);
            break;
        case ZYDIS_REGCLASS_GPR16:
            context->r_flags = u_test_16_dp(context->r_flags, &right._u16, reg_value._u16);
            break;
        case ZYDIS_REGCLASS_GPR8:
            context->r_flags = u_test_8_dp(context->r_flags, &right._u8, reg_value._u8);
            break;
        default:
            return false;
        }
    }
    else if (op_1.type == ZYDIS_OPERAND_TYPE_MEMORY && op_0.type == ZYDIS_OPERAND_TYPE_IMMEDIATE)
    {
        auto [reg_value, left_handled] = ctx->ReadOperand(&op_0);
        if (!left_handled)
            return false;

        auto [right, right_handled] = ctx->ReadOperand(&op_1);
        if (!right_handled)
            return false;

        switch (op_1.element_size)
        {
        case 64:
            context->r_flags = u_test_64_sp(context->r_flags, &right._u64, reg_value._u64);
            break;
        case 32:
            context->r_flags = u_test_32_sp(context->r_flags, &right._u32, reg_value._u32);
            break;
        case 16:
            context->r_flags = u_test_16_sp(context->r_flags, &right._u16, reg_value._u16);
            break;
        case 8:
            context->r_flags = u_test_8_sp(context->r_flags, &right._u8, reg_value._u8);
            break;
        default:
            return false;
        }
    }
    else if (op_0.type == ZYDIS_OPERAND_TYPE_MEMORY && op_1.type == ZYDIS_OPERAND_TYPE_IMMEDIATE)
    {
        auto [left, left_handled] = ctx->ReadOperand(&op_0);
        if (!left_handled)
            return false;

        auto [reg_value, right_handled] = ctx->ReadOperand(&op_1);
        if (!right_handled)
            return false;

        switch (op_0.element_size)
        {
        case 64:
            context->r_flags = u_test_64_sp(context->r_flags, &left._u64, reg_value._u64);
            break;
        case 32:
            context->r_flags = u_test_32_sp(context->r_flags, &left._u32, reg_value._u32);
            break;
        case 16:
            context->r_flags = u_test_16_sp(context->r_flags, &left._u16, reg_value._u16);
            break;
        case 8:
            context->r_flags = u_test_8_sp(context->r_flags, &left._u8, reg_value._u8);
            break;
        default:
            return false;
        }
    }
    else
    {
        return false;
    }

    ctx->SkipInstruction();
    return true;
}
