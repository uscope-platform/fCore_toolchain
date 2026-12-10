//  Copyright  2026 University of Nottingham
//  Author: Filippo Savi <filssavi@gmail.com>
//
//  Licensed under the Apache License, Version 2.0 (the "License");
//  you may not use this file except in compliance with the License.
//  You may obtain a copy of the License at
//
//      http://www.apache.org/licenses/LICENSE-2.0
//
//  Unless required by applicable law or agreed to in writing, software
//  distributed under the License is distributed on an "AS IS" BASIS,
//  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
//  See the License for the specific language governing permissions and
//  limitations under the License.



#include <gtest/gtest.h>

#include "fuzzer/fuzzer.hpp"
#include "emulator/v2/emulator_manager.hpp"
#include "backend/binary_generator.hpp"
#include "frontend/binary_loader.hpp"
#include "result_helpers.hpp"
namespace fcore {
    TEST( fuzzer, program_generation) {
        fuzzer_config cfg;
        cfg.rng_seed = 1523;
        cfg.rng_float_params = {125, 20};
        cfg.max_program_size = 35;
        cfg.active_regs = 9;
        auto created = fuzzer::create(cfg);
        ASSERT_TRUE(created);
        auto f = created.value();
        auto res = f.generate_binary();
        EXPECT_FALSE(res.binary.empty());
        ASSERT_GT(res.binary.size(), 1);
        EXPECT_LE(res.binary.size()-1, cfg.max_program_size);
        EXPECT_LE(res.inputs.size(), cfg.active_regs);

        std::vector<uint32_t> check_binary= {
            2097153,
            12,
            12,
            12,
            397456,
            10387,
            1054989,
            2324,
            4367,
            6245,
            528651,
            788758,
            8467,
            14612,
            923930,
            14386,
            800802,
            669819,
            788762,
            276681,
            10436,
            262,
            1124831561,
            526491,
            2322,
            4325,
            1050875,
            16531,
            665744,
            921819,
            929899,
            14450,
            14597,
            2117,
            1059041,
            12
        };
        EXPECT_EQ(res.binary,check_binary);

        std::unordered_map<uint32_t, float> check_inputs = {
            {2, 153.097794},
            {4, 124.245865},
            {5, 115.314125},
            {8, 110.39316},
        };
        EXPECT_EQ(check_inputs.size(), res.inputs.size());
        for (auto &k : check_inputs | std::views::keys) {
            ASSERT_TRUE(res.inputs.contains(k));
            ASSERT_EQ(res.inputs[k].size(), 1);
            ASSERT_FLOAT_EQ(res.inputs[k][0], check_inputs[k]);
        }

    }

    TEST( fuzzer, program_execution) {
        fuzzer_config cfg;
        cfg.rng_seed = 1523;
        cfg.rng_float_params = {125, 20};
        cfg.max_program_size = 35;
        cfg.active_regs = 9;
        auto created = fuzzer::create(cfg);
        ASSERT_TRUE(created);
        auto f = created.value();

        std::istringstream stream(R"(
            ldc r6, 2.0
            add r2, r1, r5
            mul r5, r6, r3
            nop
            nop
            nop
            nop
            nop
            nop
            nop
            stop
        )");

        std::map<std::string, std::vector<uint32_t>> io_map = {{"r2", {2}}, {"r1", {1}}, {"r3", {3}}};

        fcore_has has(stream, false, io_map, stream_pass_manager::high_level_language);

        std::vector<uint32_t> test_exec = has.get_executable();
        test_exec.erase(test_exec.begin()+2, test_exec.begin()+5);
        fuzzing_package pkg;
        pkg.binary = test_exec;
        pkg.inputs = {
                {2, {153.097794}},
                {1, {124.245865}},
        };
        auto mem = expect_value(f.emulate(pkg)).at(0);
        std::vector<float> result(mem.size());
        std::transform(mem.begin(), mem.end(), result.begin(),
                       [](uint32_t val) { return std::bit_cast<float>(val); });

        std::vector<float> expected_result(mem.size());
        expected_result[1] = 124.245865;
        expected_result[2] = 153.097794;
        expected_result[5] = expected_result[1] + expected_result[2];
        expected_result[6] = 2.0;
        expected_result[3] = (expected_result[1] + expected_result[2])*2    ;

        for (int i = 0; i<result.size(); i++){
            EXPECT_FLOAT_EQ(result[i], expected_result[i]);
        }
    }



    TEST( fuzzer, emu_fuzzer_e2e) {
        fuzzer_config cfg;
        cfg.rng_seed = 143;
        cfg.rng_float_params = {125, 20};
        cfg.max_program_size = 35;
        cfg.active_regs = 9;
        auto created = fuzzer::create(cfg);
        ASSERT_TRUE(created);
        auto f = created.value();


        auto pkg = f.generate_binary();
        auto mem = expect_value(f.emulate(pkg)).at(0);
        std::vector<float> result(mem.size());
        std::transform(mem.begin(), mem.end(), result.begin(),
                       [](uint32_t val) { return std::bit_cast<float>(val); });

        int i = 0;
    }


}

TEST(fuzzer, configuration_with_more_inputs_than_registers_is_rejected) {
    fuzzer_config cfg;
    cfg.max_inputs = 10;
    cfg.active_regs = 4;
    auto created = fcore::fuzzer::create(cfg);
    ASSERT_FALSE(created);
    EXPECT_EQ(created.error().code, fcore::error_code::invalid_argument);
}

namespace fcore {

TEST(fuzzer, every_channel_runs_the_program) {
    fuzzing_package package;
    // add r1, r2 into r3
    instruction_stream program;
    auto reg = [](const std::string &name, uint32_t n) {
        auto v = std::make_shared<variable>(name);
        v->set_bound_reg(n);
        return v;
    };
    program.push_back(instruction_variant(register_instruction(opcode_add, reg("r1", 1), reg("r2", 2), reg("r3", 3))));
    // the result of the add has to be out before the program stops
    for(int i = 0; i < 6; i++) program.push_back(instruction_variant(independent_instruction(opcode_nop)));
    program.push_back(instruction_variant(independent_instruction(opcode_stop)));
    std::map<std::string, std::vector<uint32_t>> dma_map;
    auto io_map = std::make_shared<std::map<std::string, std::vector<io_map_entry>>>();
    binary_generator writer;
    writer.process_stream(program, dma_map, io_map, false);

    package.binary = writer.generate_hex(false);
    // r1 differs between the channels, r2 is the same for all of them
    package.inputs = {{1, {2.0f, 10.0f, 100.0f}}, {2, {3.0f}}};
    package.n_channels = 3;

    emulator_v2::emulator_manager emulator;
    ASSERT_TRUE(emulator.set_fuzz_package("fuzz_core", package));
    ASSERT_TRUE(emulator.emulate());
    for(uint32_t channel = 0; channel < 3; channel++) {
        auto memory = emulator.dump_memory("fuzz_core", channel);
        ASSERT_TRUE(memory);
        EXPECT_EQ(std::bit_cast<float>(memory.value()[3]), package.inputs[1][channel] + 3.0f) << "channel " << channel;
    }
}

// the fuzzing testbench follows a program instruction by instruction, through one channel after the other
TEST(fuzzer, stepping_goes_through_every_channel) {
    auto reg = [](const std::string &name, uint32_t n) {
        auto v = std::make_shared<variable>(name);
        v->set_bound_reg(n);
        return v;
    };
    instruction_stream program;
    program.push_back(instruction_variant(register_instruction(opcode_add, reg("r1", 1), reg("r2", 2), reg("r3", 3))));
    for(int i = 0; i < 6; i++) program.push_back(instruction_variant(independent_instruction(opcode_nop)));
    program.push_back(instruction_variant(independent_instruction(opcode_stop)));
    std::map<std::string, std::vector<uint32_t>> dma_map;
    auto io_map = std::make_shared<std::map<std::string, std::vector<io_map_entry>>>();
    binary_generator writer;
    writer.process_stream(program, dma_map, io_map, false);

    fuzzing_package package;
    package.binary = writer.generate_hex(false);
    package.inputs = {{1, {2.0f, 10.0f, 100.0f}}, {2, {3.0f}}};
    package.n_channels = 3;

    emulator_v2::emulator_manager emulator;
    ASSERT_TRUE(emulator.set_fuzz_package("fuzz_core", package));
    ASSERT_TRUE(emulator.add_breakpoint("fuzz_core", 1));
    auto first = emulator.emulate();
    ASSERT_TRUE(first);
    ASSERT_TRUE(first.value().has_value());

    std::vector<float> results;
    debug_checkpoint checkpoint = first.value().value();
    for(int step = 0; step < 100 && checkpoint.status != "complete"; step++) {
        auto stepped = emulator.step_over();
        ASSERT_TRUE(stepped);
        checkpoint = stepped.value();
        for(const auto &write : checkpoint.writebacks) results.push_back(std::bit_cast<float>(write.data));
    }
    EXPECT_EQ(results, (std::vector<float>{5.0f, 13.0f, 103.0f}));
}
}

namespace fcore {
    // the core looks for the common io flag of the only operand in the same bit as the one of the first of two
    TEST(fuzzer, common_io_flag_of_a_one_operand_instruction) {
        auto source = std::make_shared<variable>("r5c");
        conversion_instruction instruction(opcode_abs, source, std::make_shared<variable>("r3"));
        auto raw = instruction.emit()[0];
        EXPECT_TRUE(get_common_io_flags(raw)[0]);

        binary_loader loader;
        ASSERT_TRUE(loader.load_program(std::vector<uint32_t>{0x10001, 0xc, 0xc, 0xc, raw, 0xc}));
        auto stream = loader.get_program_stream();
        EXPECT_EQ(std::get<conversion_instruction>(stream[0].get_content()).get_source()->get_name(), "r5c");
    }

    TEST(fuzzer, programs_read_the_common_io) {
        fuzzer_config cfg;
        cfg.rng_seed = 7;
        cfg.rng_float_params = {125, 20};
        cfg.max_program_size = 60;
        cfg.active_regs = 9;
        cfg.common_io = true;
        auto created = fuzzer::create(cfg);
        ASSERT_TRUE(created);
        auto f = created.value();

        uint32_t common_operands = 0;
        for(int i = 0; i < 20; i++){
            auto pkg = f.generate_binary();
            ASSERT_EQ(pkg.common_io.size(), 31);
            binary_loader loader;
            ASSERT_TRUE(loader.load_program(pkg.binary));
            // every cell has an address it is written through
            EXPECT_EQ(loader.get_common_io_mapping().size(), 31);
            for(auto instruction : loader.get_program_stream()){
                auto raw = instruction.emit()[0];
                if(instruction.get_opcode() == opcode_nop || instruction.get_opcode() == opcode_stop || instruction.get_opcode() == opcode_ldc) continue;
                auto flags = get_common_io_flags(raw);
                common_operands += flags[0] + flags[1] + flags[2];
            }
            ASSERT_TRUE(f.emulate(pkg));
        }
        EXPECT_GT(common_operands, 50);
    }

    // a program that copies a cell to a register
    TEST(fuzzer, the_emulator_reads_the_common_io_of_the_package) {
        instruction_stream program;
        program.push_back(instruction_variant(register_instruction(opcode_or, std::make_shared<variable>("r5c"),
            std::make_shared<variable>("r0"), std::make_shared<variable>("r3"))));
        for(int i = 0; i < 4; i++) program.push_back(instruction_variant(independent_instruction(opcode_nop)));
        program.push_back(instruction_variant(independent_instruction(opcode_stop)));
        binary_generator writer;
        writer.process_stream(program, false);

        fuzzing_package pkg;
        pkg.binary = writer.generate_hex(false);
        pkg.common_io[5] = 42.5f;
        emulator_v2::emulator_manager emulator;
        ASSERT_TRUE(emulator.set_fuzz_package("fuzz_core", pkg));
        ASSERT_TRUE(emulator.emulate());
        auto memory = expect_value(emulator.dump_memory("fuzz_core", 0));
        EXPECT_EQ(memory[3], std::bit_cast<uint32_t>(42.5f));
    }
}
