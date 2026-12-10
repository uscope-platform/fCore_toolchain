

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

#ifndef FCORE_TOOLCHAIN_EMULATOR_RUNNER_V2_HPP
#define FCORE_TOOLCHAIN_EMULATOR_RUNNER_V2_HPP

#include "errors/result.hpp"
#include "data_structures/emulation/v2/program_bundle.hpp"
#include "emulator/v2/backend/emulator_backend.hpp"
#include "emulator/v2/emulation_sequencer.hpp"
#include "emulator/v2/emulator_builder.hpp"
#include "emulator/v2/input_waveform_generator.hpp"
#include "emulator/erfinv_quant.hpp"

#include <random>

namespace fcore::emulator_v2 {


    class emulator_runner {
    public:

        /// Builds the runner and writes the initial values of the memories of the core
        [[nodiscard]] static result<emulator_runner> create(program_bundle &prog, const std::shared_ptr<bus_allocator> &bus_engine);

        void set_wavegen_sampling_frequency(const double &sf) {waveforms_generator.set_sampling_frequency(sf);}
        void add_waveform(const std::string& in, std::variant<square_wave_parameters, sine_wave_parameters, triangle_wave_parameters> p);

        void add_breakpoint(uint32_t addr) {backend.add_breakpoint(addr);}

        void advance_inputs() {waveforms_generator.advance();}
        void remove_breakpoint(uint32_t addr) {backend.remove_breakpoint(addr);}
        std::set<uint32_t> get_breakpoints() {return backend.get_breakpoints();}

        [[nodiscard]] result<void> inputs_phase(const core_step_metadata& info, uint32_t  channel);
        [[nodiscard]] result<round_outcome_t> emulation_phase(uint32_t  channel, int init_point);
        void set_active_channels(uint8_t ac) {active_channels = ac;}
        void reset_instruction_pointer() {backend.reset_instruction_pointer();}
        [[nodiscard]] result<debug_checkpoint> step_over(uint32_t channel);
        debug_checkpoint get_end_state();

        [[nodiscard]] result<uint32_t> dma_read(uint32_t address, uint32_t channel);
        [[nodiscard]] result<void> dma_write(uint32_t address, uint32_t channel, uint32_t data);

        void set_multichannel_debug(bool mc_debug){ multichannel_debug = mc_debug; }

        /// In a live emulation the series inputs start over when they end, as the emulation has no end
        void set_live_mode(bool live){ live_mode = live; }
        /// Changes the value of a constant input, from the next time the inputs are applied
        [[nodiscard]] result<void> set_constant_input(const std::string &name, uint32_t channel, double value);
        /// Writes the raw bits of a cell of the common io
        [[nodiscard]] result<void> set_common_io(uint32_t cell, uint32_t value);

        std::map<std::string, uint32_t> get_inputs() {return current_inputs;}

        [[nodiscard]] result<std::vector<uint32_t>> dump_memory(uint32_t channel){
            const auto memory = emulators_memory.find(channel);
            if(memory == emulators_memory.end()){
                return fail(error_code::invalid_argument, "Attempted to dump the memory of an unavailable channel: " + std::to_string(channel) + " of core: " + core_name);
            }
            return memory->second;
        }
    private:
        emulator_runner(program_bundle &prog, const std::shared_ptr<bus_allocator> &bus_engine);
        result<void> initialize_memories();

        std::mt19937 gen;
        std::uniform_int_distribution<> distrib;

        static std::vector<uint32_t> sanitize_program(const std::vector<uint32_t>&  raw_prog);
        static constexpr uint16_t code_section_index = 3;

        input_waveform_generator waveforms_generator;

        program_bundle program;
        std::string core_name;

        uint8_t active_channels;

        std::vector<uint32_t> common_io_memory;
        std::map<std::string, uint32_t> current_inputs;

        std::map<std::string, std::set<std::string>> input_override;
        core_memory_pool_t emulators_memory;
        bool multichannel_debug;
        bool live_mode = false;

        std::shared_ptr<bus_allocator> bus_engine;
        emulator_backend backend;

    };

} // fcore

#endif //FCORE_TOOLCHAIN_EMULATOR_RUNNER_V2_HPP
