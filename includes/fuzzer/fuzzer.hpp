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

#ifndef FCORE_TOOLCHAIN_FUZZER_HPP
#define FCORE_TOOLCHAIN_FUZZER_HPP

#include <cstdint>
#include <vector>
#include <map>
#include <set>
#include <fmt/format.h>

#include "fuzzer/fuzzer_rng.hpp"
#include "fCore_isa.hpp"
#include "passes/instruction_stream/stream_pass_manager.hpp"
#include "data_structures/instruction_stream/instruction_stream.hpp"
#include "backend/binary_generator.hpp"
#include "emulator/v2/emulator_manager.hpp"
#include "fuzzer/fuzzer_metadata.hpp"
#include "errors/result.hpp"

namespace fcore{


    class fuzzer {
    public:
        /// Fails if the configuration is not consistent, for example if the inputs do not fit in the active registers
        [[nodiscard]] static result<fuzzer> create(const fuzzer_config &config);
        fuzzing_package generate_binary();
        /// The registers each channel has at the end of the program
        [[nodiscard]] result<std::vector<std::vector<uint32_t>>> emulate(const fuzzing_package &pkg);
    private:
        explicit fuzzer(const fuzzer_config &config);
        static void generate_reference_model(fuzzing_package &pkg, const instruction_stream &s);
        std::vector<uint32_t> compile_binary(const instruction_stream &s);
        /// a register that has been written, or, when the common io is fuzzed, now and then one of its cells
        std::shared_ptr<variable> generate_operand(std::vector<unsigned int>& available_inputs);
        instruction_variant generate_instruction(uint32_t dest, std::vector<uint32_t>& active_registers);
        conversion_instruction generate_conversion_instruction(opcode_table_t op, uint32_t dest, std::vector<unsigned int>& available_inputs);
        register_instruction generate_register_instruction(opcode_table_t op, uint32_t dest, std::vector<unsigned int>& available_inputs);
        load_constant_instruction generate_constant_instruction(opcode_table_t op, uint32_t dest, std::vector<unsigned int>& available_inputs);
        ternary_instruction generate_ternary_instruction(opcode_table_t op, uint32_t dest, std::vector<unsigned int>& available_inputs);
        std::string generate_register(std::vector<unsigned int>& available_inputs);
        std::vector<opcode_table_t> opcodes = {
            // 0 inputs needed
            opcode_ldc,
            // 1 input needed
            opcode_itf, opcode_fti, opcode_not, opcode_rec, opcode_abs, opcode_popcnt, opcode_xor,
            // 2 inputs needed
            opcode_add, opcode_sub, opcode_mul, opcode_bgt, opcode_ble, opcode_beq,
            opcode_bne, opcode_and, opcode_or, opcode_satp, opcode_satn, opcode_bset, opcode_bsel,
            // 3 inputs needed
            opcode_csel
        };
        std::array<size_t, 4> opcode_inputs_bounds = {1, 8, 21, 22};
        static constexpr uint32_t common_io_cells = 32;
        fuzzer_rng rng;
        fuzzer_config config;
    };

}
#endif //FCORE_TOOLCHAIN_FUZZER_HPP
