//  Copyright 2022 Filippo Savi <filssavi@gmail.com>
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

#ifndef FCORE_TOOLCHAIN_EMULATOR_V2_H
#define FCORE_TOOLCHAIN_EMULATOR_V2_H

#include <utility>
#include <bitset>
#include <set>
#include <spdlog/spdlog.h>

#include "errors/result.hpp"
#include "efi_dispatcher.h"
#include "data_structures/emulation/v2/emulation_program.hpp"
#include "data_structures/emulation/v2/emulator_metadata.hpp"
#include "fCore_isa.hpp"

#if GENERAL_PURPOSE_EMULATION==1
    #include "executor/gp_executor.hpp"
#else
    #include "executor/ba_executor.hpp"
#endif

#include "emulator/emulator_metadata_common.hpp"

namespace fcore::emulator_v2{


    struct operation_result{
        uint32_t data;
        uint32_t destination;
        uint8_t pipeline_del;
        opcode_table_t opcode;
        /// the instruction the result comes from
        uint32_t instruction = 0;
    };

    /// A round either completes, nothing is returned, or hits a breakpoint, in which case the checkpoint is returned.
    typedef std::optional<debug_checkpoint> round_outcome_t;

    class emulator_backend {
    public:
        emulator_backend() = default;
        void set_program(std::vector<uint32_t> p) {prog.process_raw_program(p);};
        void set_comparator_type(const comparator_type_t &t){comparator_type = t;};
        void setup_memory(
            std::span<uint32_t> channel_mem,
            std::span<uint32_t> common_mem,
            uint8_t ac
        );
        [[nodiscard]] result<round_outcome_t> run_round(int init_point);

        void reset_instruction_pointer() {current_instruction =0;};

        [[nodiscard]] result<debug_checkpoint> step_over();
        void set_efi_selector(const efi_implementation_t sel){ efi_selector = sel;};

        std::set<uint32_t> get_breakpoints() {return breakpoints;};
        void add_breakpoint(uint32_t addr) {breakpoints.insert(addr);};
        void remove_breakpoint(uint32_t addr) {breakpoints.erase(addr);};

        void set_core_name(std::string name) {
            efi_backend.set_core_name(name);
            core_name = std::move(name);
        };

        void set_debugging(bool value) {debugging_enabled = value;};

        static std::vector<uint32_t> float_to_uint32_v(const std::vector<float> &f);

        static uint32_t float_to_uint32(float f);
        static float uint32_to_float(uint32_t u);

        debug_checkpoint produce_checkpoint(bool round_complete);

    private:


        result<void> run_instruction_by_type(const uint32_t& opcode, std::array<uint32_t, 3> operands, std::array<bool, 3> io_flags);
        result<void> queue_result(result<operation_result> op);

        result<operation_result> run_register_instruction(opcode_table_t opcode, const std::array<uint32_t, 3> &operands, std::array<bool, 3> io_flags);
        result<operation_result> run_ternary_instruction(opcode_table_t opcode, const std::array<uint32_t, 3> &operands, std::array<bool, 3> io_flags);
        result<void> run_independent_instruction(opcode_table_t opcode, const std::array<uint32_t, 3> &operands);
        result<operation_result> run_conversion_instruction(opcode_table_t opcode, const std::array<uint32_t, 3> &operands, std::array<bool, 3> io_flags);
        operation_result run_load_constant_instruction(uint32_t dest, uint32_t val);

        result<void> execute_efi(uint32_t op_a, uint32_t op_b, uint32_t dest);

        operation_result solve_writeback_conflict(std::vector<operation_result> writes);

        #if GENERAL_PURPOSE_EMULATION==1
                gp_executor exec;
        #else
                ba_executor exec;
        #endif

        int current_instruction = -1;

        bool stop_requested = false;
        bool debugging_enabled = true;
        uint8_t active_channels = 1;

        std::string core_name;
        emulation_program prog;
        efi_implementation_t efi_selector;
        comparator_type_t comparator_type;

        efi_dispatcher efi_backend;

        std::span<uint32_t> working_memory;
        std::span<uint32_t> common_io;

        std::vector<operation_result> results_pipeline;
        /// Moves the pipeline forward by one instruction, and writes the result that comes out of it
        void advance_pipeline();
        // the results that leave the pipeline in a cycle, kept to not allocate it every time, and the ones written
        // during the last instruction
        std::vector<operation_result> retire_set;
        std::vector<operation_result> last_writebacks;

        std::set<uint32_t> breakpoints;

    };

    inline std::vector<uint32_t> emulator_backend::float_to_uint32_v(const std::vector<float> &f) {
        std::vector<uint32_t> res;
            for(auto &x:f) {
                res.push_back(float_to_uint32(x));
            }
        return res;
    }
}


#endif //FCORE_TOOLCHAIN_EMULATOR_V2_H
