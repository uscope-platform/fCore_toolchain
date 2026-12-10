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


#include "passes/instruction_stream/stall_insertion.hpp"
#include "errors/invariants.hpp"

namespace fcore {
    stall_insertion::stall_insertion(int n_channels)
    : stream_pass_base("stall insertion", 1, true, high_level_pass),
    operations_tracker({}) {
        active_channels = n_channels;
        is_vector = true;
    }

    std::vector<instruction_variant> stall_insertion::apply_vector_mutable_pass(instruction_variant &element,
        uint32_t n_pass){

        auto var = element.get_content();
        if(std::holds_alternative<register_instruction>(var)) {
            return process(std::get<register_instruction>(var));
        } else if(std::holds_alternative<conversion_instruction>(var)){
            return process(std::get<conversion_instruction>(var));
        } else if(std::holds_alternative<load_constant_instruction>(var)){
            return process(std::get<load_constant_instruction>(var));
        } else if(std::holds_alternative<ternary_instruction>(var)){
            return process(std::get<ternary_instruction>(var));
        } else if(std::holds_alternative<independent_instruction>(var)){
            return process(std::get<independent_instruction>(var));
        } else if(std::holds_alternative<pseudo_instruction>(var)){
            return {element};
        } else {
            invariant_violated("unknown instruction type in the stall insertion pass");
        }

    }

    void stall_insertion::get_stalls(uint8_t reg, std::vector<instruction_variant> &instructions) {
        std::vector<instruction_variant> res;
        while(operations_tracker[reg] > 0){
            // INSERT NOP
            res.emplace_back(independent_instruction(opcode_nop));
            advance_tracker(-1);
        }
        instructions.insert(instructions.end(), res.begin(), res.end());
    }

    void stall_insertion::order_writes(uint8_t reg, uint8_t latency, std::vector<instruction_variant> &instructions) {
        while(operations_tracker[reg] > latency){
            instructions.emplace_back(independent_instruction(opcode_nop));
            advance_tracker(-1);
        }
    }

    void stall_insertion::advance_tracker(int exclusion){
        for (int i =0; i<operations_tracker.size(); i++){
            if (operations_tracker[i]> 0 && i != exclusion){
                if (active_channels > operations_tracker[i]) {
                    operations_tracker[i] = 0;
                }else {
                    operations_tracker[i] = operations_tracker[i]-active_channels;
                }
            }
        }
    }

    std::vector<instruction_variant> stall_insertion::process(const register_instruction &node){
        std::vector<instruction_variant>  result;
        auto dest  = node.get_destination()->get_bound_reg();
        auto op_a  = node.get_operand_a()->get_bound_reg();
        auto op_b  = node.get_operand_b()->get_bound_reg();
        // bset writes its first operand, and reads the register in the place of the destination, which has the value of
        // the bit. It is taken from the variable the way it is encoded
        std::optional<uint8_t> bit_value;
        if (node.get_opcode() == opcode_bset){
            bit_value = node.get_destination()->get_value().first & ((1u << fcore_register_address_width) - 1);
            dest = op_a;
        }
        if (node.get_opcode() == opcode_efi)    {
            op_b = node.get_operand_b()->get_int_value();
        }
        if( dest == -1 || op_a == -1 || (op_b == -1 && node.get_opcode() != opcode_efi)) {
            report(error(error_code::pipeline_hazard, "Encountered unbound register while inserting pipeline delay slots"));
            return {};
        }
        get_stalls(op_a, result);
        get_stalls(op_b, result);
        if(bit_value) get_stalls(*bit_value, result);
        order_writes(dest, get_latency(node.get_opcode()), result);
        result.emplace_back(node);
        operations_tracker[dest] =  get_latency(node.get_opcode());
        advance_tracker(dest);
        return result;
    }

    std::vector<instruction_variant> stall_insertion::process(const load_constant_instruction &node) {
        auto dest = node.get_destination()->get_bound_reg();
        if(dest == -1) {
            report(error(error_code::pipeline_hazard, "Encountered unbound register while inserting pipeline delay slots"));
            return {};
        }
        std::vector<instruction_variant> result;
        order_writes(dest, get_latency(opcode_ldc), result);
        result.emplace_back(node);
        operations_tracker[dest] =  get_latency(opcode_ldc);
        advance_tracker(dest);
        // with one or two channels the core spends a second pass over them on ldc, to step over the constant
        if(active_channels <= 2) advance_tracker(-1);
        return result;
    }

    std::vector<instruction_variant> stall_insertion::process(const ternary_instruction &node) {
        std::vector<instruction_variant>  result;
        auto dest  = node.get_destination()->get_bound_reg();
        auto op_a  = node.get_operand_a()->get_bound_reg();
        auto op_b  = node.get_operand_b()->get_bound_reg();
        auto op_c = node.get_operand_c()->get_bound_reg();
        if(dest == -1 || op_a == -1 || op_b == -1|| op_c == -1) {
            report(error(error_code::pipeline_hazard, "Encountered unbound register while inserting pipeline delay slots"));
            return {};
        }
        get_stalls(op_a, result);
        get_stalls(op_b, result);
        get_stalls(op_c, result);
        order_writes(dest, get_latency(node.get_opcode()), result);
        result.emplace_back(node);
        operations_tracker[dest] =  get_latency(node.get_opcode());
        advance_tracker(dest);
        return result;
    }

    // the core is done as soon as stop is decoded, and drops the results that are still in the pipeline, so stop waits
    // for all of them to be written
    std::vector<instruction_variant> stall_insertion::process(independent_instruction node) {
        std::vector<instruction_variant> result;
        if(node.get_opcode() == opcode_stop) {
            for(size_t reg = 0; reg < operations_tracker.size(); reg++) get_stalls(reg, result);
        }
        result.emplace_back(node);
        return result;
    }

    std::vector<instruction_variant>  stall_insertion::process(const conversion_instruction &node) {
        std::vector<instruction_variant>  result;
        auto dest  = node.get_destination()->get_bound_reg();
        auto src  = node.get_source()->get_bound_reg();
        if(dest == -1 || src == -1) {
            report(error(error_code::pipeline_hazard, "Encountered unbound register while inserting pipeline delay slots"));
            return {};
        }
        get_stalls(src, result);
        order_writes(dest, get_latency(node.get_opcode()), result);
        result.emplace_back(node);
        operations_tracker[dest] =  get_latency(node.get_opcode());
        advance_tracker(dest);
        return result;
    }


}

