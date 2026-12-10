//  Copyright 2025 Filippo Savi <filssavi@gmail.com>
//
//  Licensed under the Apache License, Version 2.0 (the "License");
//  you may not use this file except in compliance with the License.
//  You may obtain a copy of the License at
//
//      http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.


#include <gtest/gtest.h>
#include "passes/instruction_stream/stream_pass_manager.hpp"
#include "backend/binary_generator.hpp"
#include "data_structures/instruction_stream/instruction_stream.hpp"
#include "data_structures/common/io_map.hpp"

using namespace fcore;

TEST(pipeline_hazards, reg_instruction_stall_a) {


    auto r3 = std::make_shared<variable>("r3");
    r3->set_bound_reg(3);
    auto r4 = std::make_shared<variable>("r4");
    r4->set_bound_reg(4);
    auto r5 = std::make_shared<variable>("r5");
    r5->set_bound_reg(5);
    auto r6 = std::make_shared<variable>("r6");
    r6->set_bound_reg(6);


    binary_generator writer;

    instruction_stream program_stream;
    program_stream.push_back(instruction_variant(register_instruction(opcode_add, r3, r4, r5)));
    program_stream.push_back(instruction_variant(register_instruction(opcode_add, r5, r4, r6)));

    auto ic =  std::make_shared<instrumentation_core>();

    stream_pass_manager sman(ic, stream_pass_manager::asm_language, 1);
    auto pass_outcome = sman.apply_pass(program_stream, std::make_shared<stall_insertion>(1));
    ASSERT_TRUE(pass_outcome);
    program_stream = pass_outcome.value();

    writer.process_stream(program_stream, true);

    std::vector<uint32_t> result = writer.get_code();
    std::vector<uint32_t> gold_standard = {0xa2061, 0, 0, 0, 0, 0, 0, 0xc20a1};
    ASSERT_EQ(result, gold_standard);
}


TEST(pipeline_hazards, reg_instruction_stall_a_2_ch) {


    auto r3 = std::make_shared<variable>("r3");
    r3->set_bound_reg(3);
    auto r4 = std::make_shared<variable>("r4");
    r4->set_bound_reg(4);
    auto r5 = std::make_shared<variable>("r5");
    r5->set_bound_reg(5);
    auto r6 = std::make_shared<variable>("r6");
    r6->set_bound_reg(6);


    binary_generator writer;

    instruction_stream program_stream;
    program_stream.push_back(instruction_variant(register_instruction(opcode_add, r3, r4, r5)));
    program_stream.push_back(instruction_variant(register_instruction(opcode_add, r5, r4, r6)));

    auto ic =  std::make_shared<instrumentation_core>();

    stream_pass_manager sman(ic, stream_pass_manager::asm_language, 2);
    auto pass_outcome = sman.apply_pass(program_stream, std::make_shared<stall_insertion>(2));
    ASSERT_TRUE(pass_outcome);
    program_stream = pass_outcome.value();

    writer.process_stream(program_stream, true);

    std::vector<uint32_t> result = writer.get_code();
    std::vector<uint32_t> gold_standard = {0xa2061, 0, 0, 0, 0xc20a1};
    ASSERT_EQ(result, gold_standard);
}


TEST(pipeline_hazards, reg_instruction_stall_b) {


    auto r3 = std::make_shared<variable>("r3");
    r3->set_bound_reg(3);
    auto r4 = std::make_shared<variable>("r4");
    r4->set_bound_reg(4);
    auto r5 = std::make_shared<variable>("r5");
    r5->set_bound_reg(5);
    auto r6 = std::make_shared<variable>("r6");
    r6->set_bound_reg(6);


    binary_generator writer;

    instruction_stream program_stream;
    program_stream.push_back(instruction_variant(register_instruction(opcode_add, r3, r4, r5)));
    program_stream.push_back(instruction_variant(register_instruction(opcode_add, r4, r5, r6)));

    auto ic =  std::make_shared<instrumentation_core>();

    stream_pass_manager sman(ic, stream_pass_manager::asm_language, 1);
    auto pass_outcome = sman.apply_pass(program_stream, std::make_shared<stall_insertion>(1));
    ASSERT_TRUE(pass_outcome);
    program_stream = pass_outcome.value();

    writer.process_stream(program_stream, true);

    std::vector<uint32_t> result = writer.get_code();
    std::vector<uint32_t> gold_standard = {0xa2061, 0, 0, 0, 0, 0, 0, 0xc2881};
    ASSERT_EQ(result, gold_standard);
}


TEST(pipeline_hazards, conv_instruction_stall) {


    auto r3 = std::make_shared<variable>("r3");
    r3->set_bound_reg(3);
    auto r5 = std::make_shared<variable>("r5");
    r5->set_bound_reg(5);
    auto r6 = std::make_shared<variable>("r6");
    r6->set_bound_reg(6);


    binary_generator writer;

    instruction_stream program_stream;
    program_stream.push_back(instruction_variant(conversion_instruction(opcode_itf, r3,  r5)));
    program_stream.push_back(instruction_variant(conversion_instruction(opcode_fti, r5, r6)));


    auto ic =  std::make_shared<instrumentation_core>();

    stream_pass_manager sman(ic, stream_pass_manager::asm_language, 1);
    auto pass_outcome = sman.apply_pass(program_stream, std::make_shared<stall_insertion>(1));
    ASSERT_TRUE(pass_outcome);
    program_stream = pass_outcome.value();

    writer.process_stream(program_stream, true);

    std::vector<uint32_t> result = writer.get_code();
    std::vector<uint32_t> gold_standard = {0x2864, 0, 0, 0, 0, 0x30a5};
    ASSERT_EQ(result, gold_standard);
}



TEST(pipeline_hazards, partial_stall_needed) {


    auto r3 = std::make_shared<variable>("r3");
    r3->set_bound_reg(3);
    auto r4 = std::make_shared<variable>("r4");
    r4->set_bound_reg(4);
    auto r5 = std::make_shared<variable>("r5");
    r5->set_bound_reg(5);
    auto r6 = std::make_shared<variable>("r6");
    r6->set_bound_reg(6);
    auto r7 = std::make_shared<variable>("r7");
    r7->set_bound_reg(7);


    binary_generator writer;

    instruction_stream program_stream;
    program_stream.push_back(instruction_variant(register_instruction(opcode_add, r3, r4, r5)));
    program_stream.push_back(instruction_variant(register_instruction(opcode_add, r3, r4, r7)));
    program_stream.push_back(instruction_variant(register_instruction(opcode_add, r3, r4, r7)));
    program_stream.push_back(instruction_variant(register_instruction(opcode_add, r5, r4, r6)));

    auto ic =  std::make_shared<instrumentation_core>();

    stream_pass_manager sman(ic, stream_pass_manager::asm_language, 1);
    auto pass_outcome = sman.apply_pass(program_stream, std::make_shared<stall_insertion>(1));
    ASSERT_TRUE(pass_outcome);
    program_stream = pass_outcome.value();

    writer.process_stream(program_stream, true);

    std::vector<uint32_t> result = writer.get_code();
    std::vector<uint32_t> gold_standard = {0xa2061, 0xe2061, 0xe2061, 0, 0, 0, 0, 0xc20a1};
    ASSERT_EQ(result, gold_standard);
}


TEST(pipeline_hazards, csel_source_stall) {


    auto r3 = std::make_shared<variable>("r3");
    r3->set_bound_reg(3);
    auto r4 = std::make_shared<variable>("r4");
    r4->set_bound_reg(4);
    auto r5 = std::make_shared<variable>("r5");
    r5->set_bound_reg(5);
    auto r6 = std::make_shared<variable>("r6");
    r6->set_bound_reg(6);


    binary_generator writer;

    instruction_stream program_stream;
    program_stream.push_back(instruction_variant(ternary_instruction(opcode_csel, r6, r4, r5, r6)));
    program_stream.push_back(instruction_variant(register_instruction(opcode_add, r4,r6, r4)));


    auto ic =  std::make_shared<instrumentation_core>();

    stream_pass_manager sman(ic, stream_pass_manager::asm_language, 1);
    auto pass_outcome = sman.apply_pass(program_stream, std::make_shared<stall_insertion>(1));
    ASSERT_TRUE(pass_outcome);
    program_stream = pass_outcome.value();

    writer.process_stream(program_stream, true);

    std::vector<uint32_t> result = writer.get_code();
    std::vector<uint32_t> gold_standard = {0xa20db, 0, 0, 0x83081};
    ASSERT_EQ(result, gold_standard);
}


TEST(pipeline_hazards, csel_destination_stall) {


    auto r3 = std::make_shared<variable>("r3");
    r3->set_bound_reg(3);
    auto r4 = std::make_shared<variable>("r4");
    r4->set_bound_reg(4);
    auto r5 = std::make_shared<variable>("r5");
    r5->set_bound_reg(5);
    auto r6 = std::make_shared<variable>("r6");
    r6->set_bound_reg(6);


    binary_generator writer;

    instruction_stream program_stream;
    program_stream.push_back(instruction_variant(register_instruction(opcode_add, r4,r6, r4)));
    program_stream.push_back(instruction_variant(ternary_instruction(opcode_csel, r6, r4, r5, r6)));


    auto ic =  std::make_shared<instrumentation_core>();

    stream_pass_manager sman(ic, stream_pass_manager::asm_language, 1);
    auto pass_outcome = sman.apply_pass(program_stream, std::make_shared<stall_insertion>(1));
    ASSERT_TRUE(pass_outcome);
    program_stream = pass_outcome.value();

    writer.process_stream(program_stream, true);

    std::vector<uint32_t> result = writer.get_code();
    std::vector<uint32_t> gold_standard = {0x83081, 0, 0, 0, 0 ,0, 0, 0xa20db};
    ASSERT_EQ(result, gold_standard);
}



TEST(pipeline_hazards, ldc_stall) {


    auto r3 = std::make_shared<variable>("r3");
    r3->set_bound_reg(3);
    auto r4 = std::make_shared<variable>("r4");
    r4->set_bound_reg(4);
    auto const_var = std::make_shared<variable>("constant",4.5f);


    binary_generator writer;

    instruction_stream program_stream;
    program_stream.push_back(instruction_variant(load_constant_instruction(opcode_ldc,r4, const_var)));
    program_stream.push_back(instruction_variant(conversion_instruction(opcode_fti, r4, r3)));



    auto ic =  std::make_shared<instrumentation_core>();

    stream_pass_manager sman( ic, stream_pass_manager::asm_language, 1);
    auto pass_outcome = sman.apply_pass(program_stream, std::make_shared<stall_insertion>(1));
    ASSERT_TRUE(pass_outcome);
    program_stream = pass_outcome.value();

    writer.process_stream(program_stream, true);

    std::vector<uint32_t> result = writer.get_code();
    std::vector<uint32_t> gold_standard = {0x86,0x40900000, 0, 0x1885};
    ASSERT_EQ(result, gold_standard);
}



TEST(pipeline_hazards, ldc_stall_3_ch) {


    auto r3 = std::make_shared<variable>("r3");
    r3->set_bound_reg(3);
    auto r4 = std::make_shared<variable>("r4");
    r4->set_bound_reg(4);
    auto const_var = std::make_shared<variable>("constant",4.5f);


    binary_generator writer;

    instruction_stream program_stream;
    program_stream.push_back(instruction_variant(load_constant_instruction(opcode_ldc,r4, const_var)));
    program_stream.push_back(instruction_variant(conversion_instruction(opcode_fti, r4, r3)));


    auto ic =  std::make_shared<instrumentation_core>();

    stream_pass_manager sman( ic, stream_pass_manager::asm_language, 3);
    auto pass_outcome = sman.apply_pass(program_stream, std::make_shared<stall_insertion>(3));
    ASSERT_TRUE(pass_outcome);
    program_stream = pass_outcome.value();

    writer.process_stream(program_stream, true);

    std::vector<uint32_t> result = writer.get_code();
    std::vector<uint32_t> gold_standard = {0x86,0x40900000, 0x1885};
    ASSERT_EQ(result, gold_standard);
}

TEST(pipeline_hazards, result_collision_avoidance) {


    auto r2 = std::make_shared<variable>("r2");
    r2->set_bound_reg(2);
    auto r3 = std::make_shared<variable>("r3");
    r3->set_bound_reg(3);
    auto r5 = std::make_shared<variable>("r5");
    r5->set_bound_reg(5);
    auto r7 = std::make_shared<variable>("r7");
    r7->set_bound_reg(7);
    auto r6 = std::make_shared<variable>("r6");
    r6->set_bound_reg(6);


    auto const1 = std::make_shared<variable>("constant",1.0f);
    auto const2 = std::make_shared<variable>("constant",2.0f);
    auto const3 = std::make_shared<variable>("constant",5);

    binary_generator writer;

    instruction_stream program_stream;
    program_stream.push_back(instruction_variant(load_constant_instruction(opcode_ldc,r3, const1)));
    program_stream.push_back(instruction_variant(load_constant_instruction(opcode_ldc,r2, const2)));
    program_stream.push_back(instruction_variant(load_constant_instruction(opcode_ldc,r5, const3)));

    program_stream.push_back(instruction_variant(register_instruction(opcode_add, r3, r2,r6)));
    program_stream.push_back(instruction_variant(independent_instruction(opcode_nop)));
    program_stream.push_back(instruction_variant(conversion_instruction(opcode_itf, r5, r7)));



    auto ic =  std::make_shared<instrumentation_core>();

    stream_pass_manager sman( ic, stream_pass_manager::asm_language, 1);
    auto pass_outcome = sman.apply_pass(program_stream, std::make_shared<result_deconfliction>(1));
    ASSERT_TRUE(pass_outcome);
    program_stream = pass_outcome.value();

    writer.process_stream(program_stream, true);

    std::vector<uint32_t> result = writer.get_code();
    std::vector<uint32_t> gold_standard = {0x66,0x3F800000, 0x46,0x40000000, 0xa6, 5, 0xc1061, 0, 0, 0x38a4};
    ASSERT_EQ(result, gold_standard);
}




TEST(pipeline_hazards, ldc_after_mul) {


    auto r1 = std::make_shared<variable>("r1");
    r1->set_bound_reg(1);
    auto r2 = std::make_shared<variable>("r2");
    r2->set_bound_reg(2);
    auto r6 = std::make_shared<variable>("r6");
    r6->set_bound_reg(6);
    auto r3 = std::make_shared<variable>("r3");
    r3->set_bound_reg(3);
    auto const1 = std::make_shared<variable>("constant",1.0f);

    binary_generator writer;

    instruction_stream program_stream;
    program_stream.push_back(instruction_variant(register_instruction(opcode_mul, r6, r1,r2)));
    program_stream.push_back(instruction_variant(load_constant_instruction(opcode_ldc,r1, const1)));
    program_stream.push_back(instruction_variant(register_instruction(opcode_mul, r2, r1,r3)));



    auto ic =  std::make_shared<instrumentation_core>();

    stream_pass_manager sman( ic, stream_pass_manager::asm_language, 2);
    auto pass_outcome = sman.apply_pass(program_stream, std::make_shared<stall_insertion>(2));
    ASSERT_TRUE(pass_outcome);
    program_stream = pass_outcome.value();

    writer.process_stream(program_stream, true);

    std::vector<uint32_t> result = writer.get_code();
    std::vector<uint32_t> gold_standard = {0x408c3, 0x26,0x3F800000, 0, 0x60843};
    ASSERT_EQ(result, gold_standard);
}





TEST(pipeline_hazards, multichannel_conflict) {


    auto r1 = std::make_shared<variable>("r1");
    r1->set_bound_reg(1);
    auto r3 = std::make_shared<variable>("r3");
    r3->set_bound_reg(3);
    auto r2 = std::make_shared<variable>("r2");
    r2->set_bound_reg(2);
    auto r1c = std::make_shared<variable>("r1c");
    r1c->set_bound_reg(1);
    r1c->set_variable_class({variable_input_type, true});
    auto r63 = std::make_shared<variable>("r63");
    r63->set_bound_reg(63);

    auto c1 = std::make_shared<variable>("constant",3.5f);
    auto c2 = std::make_shared<variable>("constant",1024.0f);


    binary_generator writer;

    instruction_stream program_stream;
    program_stream.push_back(instruction_variant(load_constant_instruction(opcode_ldc,r1, c1)));
    program_stream.push_back(instruction_variant(register_instruction(opcode_mul, r63, r1,r2)));
    program_stream.push_back(instruction_variant(register_instruction(opcode_add, r63, r1c,r1)));
    program_stream.push_back(instruction_variant(load_constant_instruction(opcode_ldc,r3, c2)));



    auto ic =  std::make_shared<instrumentation_core>();

    stream_pass_manager sman( ic, stream_pass_manager::asm_language, 3);
    auto pass_outcome = sman.apply_pass(program_stream, std::make_shared<result_deconfliction>(4));
    ASSERT_TRUE(pass_outcome);
    program_stream = pass_outcome.value();

    writer.process_stream(program_stream, true);

    std::vector<uint32_t> result = writer.get_code();
    std::vector<uint32_t> gold_standard = {0x26,0x40600000, 0x40FE3, 0x1020FE1, 0, 0, 0x66, 0x44800000};
    ASSERT_EQ(result, gold_standard);
}

// with one channel ldc takes two cycles, so the popcnt after it writes its result in the same cycle as the mul does
TEST(pipeline_hazards, deconfliction_counts_the_second_cycle_of_ldc) {

    auto r1 = std::make_shared<variable>("r1");
    r1->set_bound_reg(1);
    auto r2 = std::make_shared<variable>("r2");
    r2->set_bound_reg(2);
    auto r3 = std::make_shared<variable>("r3");
    r3->set_bound_reg(3);
    auto r4 = std::make_shared<variable>("r4");
    r4->set_bound_reg(4);
    auto r5 = std::make_shared<variable>("r5");
    r5->set_bound_reg(5);
    auto const_var = std::make_shared<variable>("constant",4.5f);

    instruction_stream program_stream;
    program_stream.push_back(instruction_variant(register_instruction(opcode_mul, r1, r2, r3)));
    program_stream.push_back(instruction_variant(load_constant_instruction(opcode_ldc, r4, const_var)));
    program_stream.push_back(instruction_variant(conversion_instruction(opcode_popcnt, r1, r5)));

    auto ic =  std::make_shared<instrumentation_core>();

    stream_pass_manager sman( ic, stream_pass_manager::asm_language, 1);
    auto pass_outcome = sman.apply_pass(program_stream, std::make_shared<result_deconfliction>(1));
    ASSERT_TRUE(pass_outcome);
    program_stream = pass_outcome.value();

    ASSERT_EQ(program_stream.size(), 4);
    EXPECT_EQ(program_stream[2].get_opcode(), opcode_nop);
    EXPECT_EQ(program_stream[3].get_opcode(), opcode_popcnt);
}


// the and is faster than the add, issued right after it its result would come out first and then be overwritten
TEST(pipeline_hazards, writes_to_a_register_land_in_program_order) {

    auto r1 = std::make_shared<variable>("r1");
    r1->set_bound_reg(1);
    auto r2 = std::make_shared<variable>("r2");
    r2->set_bound_reg(2);
    auto r3 = std::make_shared<variable>("r3");
    r3->set_bound_reg(3);

    instruction_stream program_stream;
    program_stream.push_back(instruction_variant(register_instruction(opcode_add, r1, r2, r3)));
    program_stream.push_back(instruction_variant(register_instruction(opcode_and, r1, r2, r3)));

    auto ic =  std::make_shared<instrumentation_core>();

    stream_pass_manager sman( ic, stream_pass_manager::asm_language, 1);
    auto pass_outcome = sman.apply_pass(program_stream, std::make_shared<stall_insertion>(1));
    ASSERT_TRUE(pass_outcome);
    program_stream = pass_outcome.value();

    // four stalls, the difference between the latencies of the two
    ASSERT_EQ(program_stream.size(), 6);
    EXPECT_EQ(program_stream[5].get_opcode(), opcode_and);
}

// with two channels ldc takes two passes over them, which moves the popcnt after it clear of the results of the mul
TEST(pipeline_hazards, deconfliction_counts_the_second_pass_of_ldc_on_two_channels) {

    auto reg = [](const std::string &name, uint32_t n) {
        auto v = std::make_shared<variable>(name);
        v->set_bound_reg(n);
        return v;
    };
    auto const_var = std::make_shared<variable>("constant",4.5f);

    // the mul writes in the cycles 6 and 7. The popcnt, which takes 3, is issued in the cycle 2 + 4 = 6 after the ldc,
    // so it writes in the cycles 9 and 10 and is left where it is
    instruction_stream program_stream;
    program_stream.push_back(instruction_variant(register_instruction(opcode_mul, reg("r1", 1), reg("r2", 2), reg("r3", 3))));
    program_stream.push_back(instruction_variant(load_constant_instruction(opcode_ldc, reg("r4", 4), const_var)));
    program_stream.push_back(instruction_variant(conversion_instruction(opcode_popcnt, reg("r1", 1), reg("r5", 5))));

    auto ic =  std::make_shared<instrumentation_core>();

    stream_pass_manager sman( ic, stream_pass_manager::asm_language, 2);
    auto pass_outcome = sman.apply_pass(program_stream, std::make_shared<result_deconfliction>(2));
    ASSERT_TRUE(pass_outcome);

    ASSERT_EQ(pass_outcome.value().size(), 3);
}

namespace {
    // the opcodes of a program once the stalls are in
    std::vector<opcode_table_t> with_stalls(const std::vector<instruction_variant> &instructions) {
        instruction_stream program;
        for(const auto &i : instructions) program.push_back(i);
        auto ic = std::make_shared<instrumentation_core>();
        stream_pass_manager sman(ic, stream_pass_manager::asm_language, 1);
        auto outcome = sman.apply_pass(program, std::make_shared<stall_insertion>(1));
        EXPECT_TRUE(outcome);
        std::vector<opcode_table_t> opcodes;
        if(outcome) for(size_t i = 0; i < outcome.value().size(); i++) opcodes.push_back(outcome.value()[i].get_opcode());
        return opcodes;
    }

    std::shared_ptr<variable> in_register(uint32_t n) {
        auto v = std::make_shared<variable>("r" + std::to_string(n));
        v->set_bound_reg(n);
        return v;
    }

    instruction_variant three_registers(opcode_table_t op, uint32_t a, uint32_t b, uint32_t dest) {
        return instruction_variant(register_instruction(op, in_register(a), in_register(b), in_register(dest)));
    }
}

// bset writes its first operand
TEST(pipeline_hazards, reading_the_result_of_bset_waits_for_it) {
    auto opcodes = with_stalls({three_registers(opcode_bset, 1, 2, 3), three_registers(opcode_add, 1, 4, 5)});
    EXPECT_EQ(opcodes, (std::vector<opcode_table_t>{opcode_bset, opcode_nop, opcode_nop, opcode_add}));
}

// and reads the register in the place of the destination, which has the value of the bit
TEST(pipeline_hazards, bset_waits_for_the_value_of_the_bit) {
    auto opcodes = with_stalls({three_registers(opcode_add, 6, 7, 3), three_registers(opcode_bset, 1, 2, 3)});
    std::vector<opcode_table_t> expected = {opcode_add};
    expected.insert(expected.end(), 6, opcode_nop);
    expected.push_back(opcode_bset);
    EXPECT_EQ(opcodes, expected);
}
