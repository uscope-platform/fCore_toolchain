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
#include "fuzzer/fuzzer.hpp"
#include "errors/invariants.hpp"


namespace fcore {
    fuzzer::fuzzer(const fuzzer_config& config) : rng(config.rng_seed, config.rng_float_params), config(config){
    }

    result<fuzzer> fuzzer::create(const fuzzer_config& config) {
        if (config.max_inputs > config.active_regs){
            return fail(error_code::invalid_argument, "There needs to be enough registers active to fit all the possible inputs");
        }
        if (config.n_channels == 0){
            return fail(error_code::invalid_argument, "The core needs at least one channel");
        }
        return fuzzer(config);
    }

    fuzzing_package fuzzer::generate_binary() {
        fuzzing_package result;
        result.n_channels = config.n_channels;
        std::vector<uint32_t> active_registers;
        instruction_stream program;
        uint8_t n_inputs = rng.generate_int({config.min_inputs, config.max_inputs});
        for (int i = 0; i < n_inputs; i++){
            int reg_n = 0;
            do {
                reg_n =  rng.generate_int({1, config.active_regs});
            } while (result.inputs.contains(reg_n));
            active_registers.push_back(reg_n);
            // different on every channel, so that a channel that gets the value of another one shows
            for (int channel = 0; channel < config.n_channels; channel++) result.inputs[reg_n].push_back(rng.generate_float());
        }
        if (config.common_io){
            for (uint32_t cell = 1; cell < common_io_cells; cell++) result.common_io[cell] = rng.generate_float();
        }
        auto size = rng.generate_int({config.min_program_size, config.max_program_size});

        for (int i = 0; i < size; i++) {
            auto reg_n =  rng.generate_int({1, config.active_regs});
            program.push_back(generate_instruction(reg_n, active_registers));
            if (!std::ranges::contains(active_registers, reg_n)) active_registers.push_back(reg_n);
        }
        program.push_back(instruction_variant(independent_instruction(opcode_stop)));
        result.binary = compile_binary(program);
        generate_reference_model(result, program);
        return result;
    }

    result<std::vector<std::vector<uint32_t>>> fuzzer::emulate(const fuzzing_package& pkg){

        emulator_v2::emulator_manager emu_manager;
        if(auto set = emu_manager.set_fuzz_package("fuzz_core", pkg); !set) return fail(std::move(set).error());
        if(auto emulated = emu_manager.emulate(); !emulated) return fail(std::move(emulated).error());
        std::vector<std::vector<uint32_t>> channels;
        for(uint32_t channel = 0; channel < pkg.n_channels; channel++){
            auto memory = emu_manager.dump_memory("fuzz_core", channel);
            if(!memory) return fail(std::move(memory).error());
            channels.push_back(std::move(memory).value());
        }
        return channels;
    }


    std::vector<uint32_t> fuzzer::compile_binary(const instruction_stream& s){

        std::shared_ptr<instrumentation_core> ic = nullptr;

        stream_pass_manager sman(ic, stream_pass_manager::high_level_language, config.n_channels);


        // the fuzzer builds valid streams by construction, a failure here is a bug in the toolchain or the generator
        auto processed = sman.process_stream(s);
        if(!processed) invariant_violated(processed.error().what());
        instruction_stream program_stream = processed.value();

        auto amap = std::make_shared<std::map<std::string, std::vector<io_map_entry>>>();

        std::map<std::string, std::vector<uint32_t>> dma_map;

        // the common io is written through the DMA, so the program has to map an address to each of its cells
        if (config.common_io){
            for (uint32_t cell = 1; cell < common_io_cells; cell++){
                auto name = "common_" + std::to_string(cell);
                io_map_entry e(-1, cell, "m");
                e.common_io = true;
                dma_map[name] = {cell};
                amap->insert({name, {e}});
            }
        }
        binary_generator writer;
        writer.process_stream(program_stream, dma_map, amap, false);
        return writer.generate_hex(false);
    }

    instruction_variant fuzzer::generate_instruction(uint32_t dest,std::vector<uint32_t>& active_registers) {
        auto max_opcode = opcode_inputs_bounds[std::min<size_t>(3, active_registers.size())];
        auto idx = rng.generate_int({0, max_opcode-1});
        auto opcode = opcodes[idx];
        switch (fcore_op_types[opcode]) {
            case isa_conversion_instruction:
                return instruction_variant(generate_conversion_instruction(opcode, dest, active_registers));
            case isa_register_instruction:
                return instruction_variant(generate_register_instruction(opcode, dest, active_registers));
            case isa_load_constant_instruction:
                return instruction_variant(generate_constant_instruction(opcode, dest, active_registers));
            case isa_ternary_instruction:
                return instruction_variant(generate_ternary_instruction(opcode, dest, active_registers));
            case isa_independent_instruction:
            case isa_pseudo_instruction:
            default:
                invariant_violated("attempted generation of an instruction type unsuitable for fuzzing");
        }
    }
    conversion_instruction fuzzer::generate_conversion_instruction(opcode_table_t op, uint32_t dest, std::vector<unsigned int>& available_inputs){
        std::string dst = "r" + std::to_string(dest);
        return {op,
            generate_operand(available_inputs),
            std::make_shared<variable>(dst)
        };
    }

    register_instruction fuzzer::generate_register_instruction(opcode_table_t op, uint32_t dest, std::vector<unsigned int>& available_inputs){
        std::string dst = "r" + std::to_string(dest);
        // bset takes all of its operands from the registers, it writes the first one
        if (op == opcode_bset){
            return {
                op,
                std::make_shared<variable>(generate_register(available_inputs)),
                std::make_shared<variable>(generate_register(available_inputs)),
                std::make_shared<variable>(dst)
            };
        }
        return {
            op,
            generate_operand(available_inputs),
            generate_operand(available_inputs),
            std::make_shared<variable>(dst)
        };
    }

    load_constant_instruction fuzzer::generate_constant_instruction(opcode_table_t op, uint32_t dest, std::vector<unsigned int>& available_inputs){
        std::string dst = "r" + std::to_string(dest);
        auto c_val = rng.generate_float();
        auto c = std::make_shared<variable>("constant" + std::to_string(c_val), c_val);
        return {
            op,
            std::make_shared<variable>(dst),
            c
        };
    }

    ternary_instruction fuzzer::generate_ternary_instruction(opcode_table_t op, uint32_t dest, std::vector<unsigned int>& available_inputs){
        std::string dst = "r" + std::to_string(dest);
        return {
            op,
            std::make_shared<variable>(dst),
            generate_operand(available_inputs),
            generate_operand(available_inputs),
            std::make_shared<variable>(dst)
        };
    }

    std::shared_ptr<variable> fuzzer::generate_operand(std::vector<unsigned int>& available_inputs) {
        if (!config.common_io || rng.generate_int({0, 3}) != 0) {
            return std::make_shared<variable>(generate_register(available_inputs));
        }
        auto cell = rng.generate_int({1, common_io_cells - 1});
        auto operand = std::make_shared<variable>("r" + std::to_string(cell) + "c");
        operand->set_variable_class({variable_input_type, true});
        operand->set_bound_reg(cell);
        return operand;
    }

    std::string fuzzer::generate_register(std::vector<unsigned int>& available_inputs) {
        auto reg = available_inputs[rng.generate_int({0, available_inputs.size()-1})];
        if (!std::ranges::contains(available_inputs, reg)) available_inputs.push_back(reg);
        return "r" + std::to_string(reg);
    }


    void fuzzer::generate_reference_model(fuzzing_package &pkg,const instruction_stream &s) {

        std::stringstream r_stream;
        for (auto &[reg, values]: pkg.inputs){
            r_stream << fmt::format("r{} = {}", reg, values.front());
            for (size_t channel = 1; channel < values.size(); channel++) r_stream << fmt::format(", {}", values[channel]);
            r_stream << "\n";
        }
        for (auto &[cell, value]: pkg.common_io){
            r_stream << fmt::format("r{}c = {}\n", cell, value);
        }
        for (auto &instr: s){
            r_stream <<  instr.to_c() + "\n";
        }
        pkg.reference = r_stream.str();
    }

}
