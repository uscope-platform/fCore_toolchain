// Copyright 2021 University of Nottingham Ningbo China
// Author: Filippo Savi <filssavi@gmail.com>
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "emulator/v2/backend/emulator_backend.hpp"

namespace fcore::emulator_v2{


    void emulator_backend::setup_memory(
        std::span<uint32_t> channel_mem,
        std::span<uint32_t> common_mem,
        uint8_t ac
    ) {
        spdlog::trace("Setup memory");
        working_memory = channel_mem;
        common_io = common_mem;
        active_channels = ac;
    }

    result<round_outcome_t> emulator_backend::run_round(
            int init_point
    ) {


        for(current_instruction = init_point; current_instruction<prog.size(); current_instruction++){

            bool skip_breakpoint = current_instruction == init_point;
            auto opcode = get_opcode(prog[current_instruction].instruction);
            auto operands  = get_operands(prog[current_instruction].instruction);
            auto io_flags =get_common_io_flags(prog[current_instruction].instruction);

            if(breakpoints.contains(current_instruction) & !skip_breakpoint & debugging_enabled){
                spdlog::trace("Breakpoint Hit at line {0}",  current_instruction);
                return round_outcome_t{produce_checkpoint(false)};
            }

            spdlog::trace("Running instruction {0}: opcode = {1}", current_instruction, fcore_string_map[opcode]);


            if(auto executed = run_instruction_by_type(opcode, operands, io_flags); !executed){
                return fail(std::move(executed).error().with_context(
                    "running instruction " + std::to_string(current_instruction) + " of core " + core_name));
            }

            if(stop_requested){
                break;
            }
        }
        current_instruction = -1;
        stop_requested = false;
        return round_outcome_t{};

    }

    result<debug_checkpoint> emulator_backend::step_over() {
        if(current_instruction == -1) {
            reset_instruction_pointer();
        };
        auto opcode = get_opcode(prog[current_instruction].instruction);
        auto operands  = get_operands(prog[current_instruction].instruction);
        auto io_flags =get_common_io_flags(prog[current_instruction].instruction);
        if(auto executed = run_instruction_by_type(opcode, operands, io_flags); !executed){
            return fail(std::move(executed).error().with_context(
                "running instruction " + std::to_string(current_instruction) + " of core " + core_name));
        }

        debug_checkpoint res;


        if(stop_requested){
            current_instruction = 0;
            res =  produce_checkpoint(true);
            stop_requested = false;
        } else {
            current_instruction++;
            res =  produce_checkpoint(false);
        }

        return res;
    }

    result<void> emulator_backend::queue_result(result<operation_result> op) {
        if(!op) return fail(std::move(op).error());
        results_pipeline.push_back(op.value());
        results_pipeline.back().instruction = current_instruction;
        return {};
    }

    result<void> emulator_backend::run_instruction_by_type(const uint32_t& raw_opcode, std::array<uint32_t, 3> operands, std::array<bool, 3> io_flags) {
        auto opcode = static_cast<opcode_table_t>(raw_opcode);
        result<void> issued;
        switch (fcore_op_types[fcore_opcodes_reverse[opcode]]) {
            case isa_independent_instruction:
                issued = run_independent_instruction(opcode, operands);
                break;
            case isa_register_instruction:
                if (opcode == opcode_efi) issued = execute_efi(operands[0], operands[1], operands[2]);
                else issued = queue_result(run_register_instruction(opcode,operands, io_flags));
                break;
            case isa_conversion_instruction:
                issued = queue_result(run_conversion_instruction(opcode, operands, io_flags));
                break;
            case isa_ternary_instruction:
                issued = queue_result(run_ternary_instruction(opcode,operands, io_flags));
                break;
            case isa_load_constant_instruction:
                results_pipeline.push_back(run_load_constant_instruction(operands[0], prog[current_instruction].load_constant));
                results_pipeline.back().instruction = current_instruction;
                break;
            default:
                break;
        }
        if(!issued) return issued;
        last_writebacks.clear();
        advance_pipeline();
        // with one or two channels the core spends a second pass over them on ldc, to step over the constant
        if(fcore_opcodes_reverse[opcode] == opcode_ldc && active_channels <= 2) advance_pipeline();
        return {};
    }

    void emulator_backend::advance_pipeline() {
        retire_set.clear();
        std::erase_if(results_pipeline, [&](operation_result& res) {
            if(res.pipeline_del == 0 || (active_channels > 1 && res.pipeline_del< active_channels)) {
                retire_set.push_back(res);
                return true;
            } else {
                if (active_channels > res.pipeline_del) res.pipeline_del = 0;
                else res.pipeline_del -= active_channels;
                return false;
            }
        });
        if (!retire_set.empty()){
            const auto wb_op = solve_writeback_conflict(retire_set);
            working_memory[wb_op.destination] = wb_op.data;
            last_writebacks.push_back(wb_op);
        }
    }

    result<operation_result> emulator_backend::run_ternary_instruction(opcode_table_t opcode, const std::array<uint32_t, 3> &operands, std::array<bool, 3> io_flags) {

        uint32_t op_a = operands[0];
        uint32_t op_b = operands[1];
        uint32_t op_c = operands[2];

        uint32_t a,b,c;

        if(io_flags[0]){
            a = common_io[op_a];
        } else {
            a = working_memory[op_a];
        }

        if(io_flags[1]){
            b = common_io[op_b];
        } else {
            b = working_memory[op_b];
        }

        if(io_flags[2]){
            c = common_io[op_c];
        } else {
            c = working_memory[op_c];
        }

        uint32_t op_value;
        uint32_t writeback_address = op_a;
        switch (opcode) {
            case opcode_csel:
                op_value = exec.execute_csel(a, b, c);
                break;
            default:
                return fail(error_code::not_supported, "Encountered the following unimplemented operation: " + std::string(fcore_string_map[opcode]));
        }

        auto op = static_cast<uint32_t>(opcode);
        return operation_result{op_value, writeback_address, fcore_execution_latencies[fcore_opcodes_reverse[op]]};
    }

    result<operation_result> emulator_backend::run_register_instruction(opcode_table_t opcode, const std::array<uint32_t, 3> &operands, std::array<bool, 3> io_flags) {


        uint32_t dest = operands[2];
        uint32_t op_a = operands[0];
        uint32_t op_b = operands[1];


        uint32_t a, b;
        if(io_flags[0]){
            a = common_io[op_a];
        } else {
            a = working_memory[op_a];
        }

        if(io_flags[1]){
            b = common_io[op_b];
        } else {
            b = working_memory[op_b];
        }

        uint32_t op_value;
        result<uint32_t> computed;
        uint32_t writeback_address = dest;
        switch (opcode) {
            case opcode_add:
                computed = exec.execute_add(a, b);
                if(!computed) return fail(std::move(computed).error());
                op_value = computed.value();
                break;
            case opcode_sub:
                computed = exec.execute_sub(a, b);
                if(!computed) return fail(std::move(computed).error());
                op_value = computed.value();
                break;
            case opcode_mul:
                computed = exec.execute_mul(a, b);
                if(!computed) return fail(std::move(computed).error());
                op_value = computed.value();
                break;
            case opcode_and:
                op_value = exec.execute_and(a, b);
                break;
            case opcode_or:
                op_value = exec.execute_or(a, b);
                break;
            case opcode_xor:
                op_value = exec.execute_xor(a, b);
                break;
            case opcode_satp:
                op_value = exec.execute_satp(a, b);
                break;
            case opcode_satn:
                op_value  = exec.execute_satn(a, b);
                break;
            case opcode_beq:
                computed = exec.execute_compare_eq(a, b, comparator_type);
                if(!computed) return fail(std::move(computed).error());
                op_value = computed.value();
                break;
            case opcode_bne:
                computed = exec.execute_compare_ne(a, b, comparator_type);
                if(!computed) return fail(std::move(computed).error());
                op_value = computed.value();
                break;
            case opcode_bgt:
                computed = exec.execute_compare_gt(a, b, comparator_type);
                if(!computed) return fail(std::move(computed).error());
                op_value = computed.value();
                break;
            case opcode_ble:
                computed = exec.execute_compare_le(a, b, comparator_type);
                if(!computed) return fail(std::move(computed).error());
                op_value = computed.value();
                break;
            case opcode_bset:
                op_value = exec.execute_bset(working_memory[op_a], working_memory[op_b], working_memory[dest]);
                writeback_address = op_a;
                break;
            case opcode_bsel:
                op_value = exec.execute_bsel(a, b);
                break;
            default:
                return fail(error_code::not_supported, "Encountered the following unimplemented operation: " + std::string(fcore_string_map[opcode]));
        }
        auto op = static_cast<uint32_t>(opcode);
        return operation_result{op_value, writeback_address, fcore_execution_latencies[fcore_opcodes_reverse[op]], opcode};
    }

    result<void> emulator_backend::run_independent_instruction(opcode_table_t opcode, const std::array<uint32_t, 3> &operands) {

        switch (opcode) {
            case opcode_nop:
                break;
            case opcode_stop:
                stop_requested = true;
                break;
            default:
                return fail(error_code::not_supported, "Encountered the following unimplemented operation: " + std::string(fcore_string_map[opcode]));
        }
        return {};
    }

    result<operation_result> emulator_backend::run_conversion_instruction(opcode_table_t opcode, const std::array<uint32_t, 3> &operands, std::array<bool, 3> io_flags) {


        uint32_t src;
        if(io_flags[0]){
            src = common_io[operands[0]];
        } else {
            src = working_memory[operands[0]];
        }
        uint32_t dest = operands[1];

        uint32_t op_value;
        result<uint32_t> computed;

        switch (opcode) {
            case opcode_rec:
                computed = exec.execute_rec(src);
                if(!computed) return fail(std::move(computed).error());
                op_value = computed.value();
                break;
            case opcode_fti:
                computed = exec.execute_fti(src);
                if(!computed) return fail(std::move(computed).error());
                op_value = computed.value();
                break;
            case opcode_itf:
                computed = exec.execute_itf(src);
                if(!computed) return fail(std::move(computed).error());
                op_value = computed.value();
                break;
            case opcode_not:
                op_value = exec.execute_not(src);
                break;
            case opcode_abs:
                op_value = exec.execute_abs(src);
                break;
            case opcode_popcnt:
                op_value = exec.execute_popcnt(src);
                break;
            default:
                return fail(error_code::not_supported, "Encountered the following unimplemented operation: " + std::string(fcore_string_map[opcode]));
        }

        auto op = static_cast<uint32_t>(opcode);
        return operation_result{op_value, dest, fcore_execution_latencies[fcore_opcodes_reverse[op]], opcode};

    }

    operation_result emulator_backend::run_load_constant_instruction(uint32_t dest, uint32_t val) {
        return {val, dest, fcore_execution_latencies[opcode_ldc], opcode_ldc};
    }


    result<void> emulator_backend::execute_efi(uint32_t op_a, uint32_t op_b, uint32_t dest) {
        return efi_backend.emulate_efi(efi_selector, op_a, op_b, dest, working_memory);
    }

    operation_result emulator_backend::solve_writeback_conflict(std::vector<operation_result> writes) {
        if (writes.size()==1) return writes[0];
        spdlog::warn("Writeback collision detected on core {}", core_name);
        int selected_index = 0;
        std::vector<std::pair<uint8_t, operation_result>> ordered_retires;
        ordered_retires.emplace_back(writeback_priorities.at(writes[0].opcode), writes[0]);
        for(int i=1; i<writes.size(); i++) {
            auto first_retire = ordered_retires.front();
            if(first_retire.first < writeback_priorities.at(writes[i].opcode)) {
                ordered_retires.insert(ordered_retires.begin(), {writeback_priorities.at(writes[i].opcode), writes[i]});
            } else {
                ordered_retires.emplace_back(writeback_priorities.at(writes[i].opcode), writes[i]);
            }
        }
        return ordered_retires[0].second;
    }

    uint32_t emulator_backend::float_to_uint32(float f) {
        return executor_base::float_to_uint32(f);
    }

    float emulator_backend::uint32_to_float(uint32_t u) {
        return executor_base::uint32_to_float(u);
    }



    debug_checkpoint emulator_backend::produce_checkpoint(bool round_complete) {
        debug_checkpoint ret;
        ret.core_name = core_name;
        ret.completed_round = round_complete;
        ret.memory_view = std::vector(working_memory.begin(), working_memory.end());
        ret.breakpoint = current_instruction;
        for(const operation_result &write : last_writebacks) {
            ret.writebacks.push_back({write.instruction, write.destination, write.data});
        }
        if(round_complete)
            ret.status = "complete";
        else
            ret.status = "in_progress";
        return ret;
    }

}
