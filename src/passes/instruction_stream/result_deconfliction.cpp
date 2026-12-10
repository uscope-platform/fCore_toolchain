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


#include "passes/instruction_stream/result_deconfliction.hpp"

namespace fcore {

    result_deconfliction::result_deconfliction(uint8_t ac) :
    stream_pass_base("results deconfliction", 2, true, high_level_pass){
        is_standalone = true;
        active_channels = ac;
        // an instruction takes at most two cycles per channel, and its result comes out less than 256 cycles later
        allocated_writeback_slots = std::vector(2*fcore_max_binary_size*active_channels + 256, false);
    }

    instruction_stream result_deconfliction::standalone(const instruction_stream& in_stream){
        instruction_stream out_stream = in_stream;
        bool deconfliction_done = false;
        std::optional<instruction_stream> pass_result;
        while (!deconfliction_done){
            std::ranges::fill(allocated_writeback_slots, false);
            pass_result = deconflict(out_stream);
            deconfliction_done = pass_result.has_value();
        }
        return pass_result.value();
    }

    std::optional<instruction_stream> result_deconfliction::deconflict(instruction_stream& in){
        // with one or two channels the core spends a second pass over them on each ldc, which delays everything after it
        int extra_cycles = 0;
        for (int i = 0; i< in.size(); i++){
            auto opcode = in[i].get_opcode();
            if (opcode == opcode_stop){
                return in;
            }
            if (opcode == opcode_nop || opcode == opcode_efi ) continue;
            for (int j = 0 ; j<active_channels; j++){
                auto writeback_index = i*active_channels + extra_cycles + fcore_execution_latencies[opcode] +j;
                if (allocated_writeback_slots[writeback_index]){
                    in.insert(instruction_variant(independent_instruction(opcode_nop)), i);
                    return {};
                }
                allocated_writeback_slots[writeback_index] = true;
            }
            if(opcode == opcode_ldc && active_channels <= 2) extra_cycles += active_channels;
        }
        return in;
    }
}
