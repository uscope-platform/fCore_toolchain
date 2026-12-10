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

#include "passes/high_level/optimizations/constant_propagation.hpp"

namespace fcore{

    constant_propagation::constant_propagation() : pass_base("Constant Propagation Pass"){
    }

    pass_result constant_propagation::process_global(std::shared_ptr<ast_code_block> element, const std::vector<std::shared_ptr<ast_definition>> &globals) {

        tracker.clear();

        std::vector<std::shared_ptr<ast_node>> new_content;
        std::vector<std::shared_ptr<ast_node>> content = element->get_content();
        int instr_idx = 0;

        for(auto & i : content){
            bool const_found = map_constants(i, instr_idx);
            if(failed()) return finish(element);
            if(!const_found) {
                new_content.push_back(i);
                instr_idx++;
            } else {
                if(i->node_type == hl_ast_node_type_definition){
                    auto def_class = std::static_pointer_cast<ast_definition>(i)->get_variable()->get_variable_class();
                    if( def_class.iom_spec == variable_memory_type || def_class.iom_spec == variable_output_type){
                        new_content.push_back(i);
                        instr_idx++;
                    }
                }
            }
        }

        content.clear();
        content.reserve(new_content.size());

        for(uint32_t i = 0; i<new_content.size(); ++i){
            auto new_item = propagate_constant(new_content[i],i);
            if(failed()) return finish(element);
            content.push_back(new_item);
        }
        new_content.clear();
        new_content.reserve(content.size());

        for(auto &item:content){
            new_content.push_back(purge_definition(item));
        }

        element->set_content(new_content);

        return finish(element);

    }

    std::shared_ptr<ast_node> constant_propagation::purge_definition(std::shared_ptr<ast_node> element) {
        if(element->node_type==hl_ast_node_type_definition){
            auto def = std::static_pointer_cast<ast_definition>(element);
            if(def->is_scalar()){
                if(tracker.needs_purging(def->get_name(), {0})){
                    if(def->get_variable()->get_variable_class().iom_spec != variable_output_type && def->get_variable()->get_variable_class().iom_spec != variable_memory_type){
                        def->set_array_initializer({});
                    }
                }
            }else {
                bool array_needs_purging = true;
                auto init_list = def->get_array_initializer();
                for(uint32_t i = 0; i<init_list.size(); ++i){
                    array_needs_purging &= tracker.needs_purging(def->get_name(), {i});
                }
                if(array_needs_purging){
                    def->set_array_initializer({});
                }
            }

        }
        return element;
    }


    std::shared_ptr<ast_node> constant_propagation::propagate_constant(std::shared_ptr<ast_node> element, int instr_idx) {

        if(element->node_type == hl_ast_node_type_expr){
            return propagate_constant(std::static_pointer_cast<ast_expression>(element), instr_idx);
        } else if(element->node_type == hl_ast_node_type_definition){
            return propagate_constant(std::static_pointer_cast<ast_definition>(element), instr_idx);
        } else if(element->node_type == hl_ast_node_type_operand){
            return propagate_constant(std::static_pointer_cast<ast_operand>(element), instr_idx);
        } else{
            return element;
        }
    }

    std::shared_ptr<ast_node> constant_propagation::propagate_constant(std::shared_ptr<ast_expression> element, int instr_idx) {
        if(element->is_immediate()){
            return element;
        }

        std::shared_ptr<ast_node> new_rhs;

        if(element->get_rhs()->node_type == hl_ast_node_type_operand) {
            new_rhs = propagate_constant(std::static_pointer_cast<ast_operand>(element->get_rhs()), instr_idx);
        } else {
            new_rhs = propagate_constant(element->get_rhs(), instr_idx);
        }
        element->set_rhs(new_rhs);

        if(auto lhs = element->get_lhs()){
            if(element->get_type() != ast_expression::ASSIGN || element->assignment_reads_lhs()){
                std::shared_ptr<ast_node> new_lhs;
                if(lhs.value()->node_type == hl_ast_node_type_operand) {
                    new_lhs = propagate_constant( std::static_pointer_cast<ast_operand>(lhs.value()), instr_idx);
                } else {
                    new_lhs = propagate_constant(lhs.value(), instr_idx);
                }
                element->set_lhs(new_lhs);
            } else{
                auto op = std::static_pointer_cast<ast_operand>(lhs.value());
                std::vector<std::shared_ptr<ast_node>> new_idx;
                for (auto &item: op->get_array_index()) {
                    new_idx.push_back(propagate_constant(item, instr_idx));
                }
                op->set_array_index(new_idx);
            }


        }
        return element;
    }

    std::shared_ptr<ast_node> constant_propagation::propagate_constant(std::shared_ptr<ast_definition> element, int instr_idx) {
        if(element->is_initialized()){
            std::shared_ptr<ast_node> initializer = element->get_scalar_initializer();
            std::shared_ptr<ast_node> new_init = propagate_constant(initializer, instr_idx);
            element->set_scalar_initializer(new_init);

        }
        return element;
    }

    std::shared_ptr<ast_operand> constant_propagation::propagate_constant(std::shared_ptr<ast_operand> element, int instr_idx) {

        std::shared_ptr<ast_operand> ret_operand;

        if(element->get_type() != var_type_int_const && element->get_type() != var_type_float_const){
            if(element->get_type()==var_type_array){
                std::vector<std::shared_ptr<ast_node>> new_idx;
                for (auto &item: element->get_array_index()) {
                    new_idx.push_back(propagate_constant(item, instr_idx));
                }
                element->set_array_index(new_idx);
                ret_operand = element;
                std::vector<uint32_t> indices = get_index_array(element);
                if(!indices.empty()){
                    if(tracker.is_constant(element->get_name(), instr_idx, indices)){

                        auto tracked = tracker.get_constant(element->get_name(), instr_idx, indices);
                        if(!tracked){
                            report(std::move(tracked).error());
                            return element;
                        }
                        std::shared_ptr<ast_operand> new_const = tracked.value();
                        new_const->get_variable()->set_variable_class(element->get_variable()->get_variable_class());
                        std::string var_name = element->get_name();
                        for(auto &item:indices){
                            var_name += "_" + std::to_string(item);
                        }
                        new_const->set_name(var_name);
                        ret_operand =  new_const;
                    }
                }


            } else{
                if(tracker.is_constant(element->get_name(), instr_idx , {0})){
                    auto tracked = tracker.get_constant(element->get_name(), instr_idx, {0});
                    if(!tracked){
                        report(std::move(tracked).error());
                        return element;
                    }
                    std::shared_ptr<ast_operand> new_const = tracked.value();
                    new_const->set_name(element->get_name());
                    new_const->get_variable()->set_variable_class(element->get_variable()->get_variable_class());
                    ret_operand =  new_const;
                } else{
                    ret_operand =  element;
                }
            }

        } else{
            ret_operand =  element;
        }

        if(element->get_variable()->get_bound_reg() != -1){
            ret_operand->get_variable()->set_bound_reg(element->get_variable()->get_bound_reg());
        }
        return ret_operand;
    }

    bool constant_propagation::map_constants(const std::shared_ptr<ast_node>& element, int instr_idx) {

        if(element->node_type == hl_ast_node_type_definition) {
            return map_constants(std::static_pointer_cast<ast_definition>(element), instr_idx);
        } else if(element->node_type == hl_ast_node_type_expr){
            return map_constants(std::static_pointer_cast<ast_expression>(element), instr_idx);
        } else
            return false;

    }

    bool constant_propagation::map_constants(const std::shared_ptr<ast_definition>& element, int instr_idx) {
        if (
                element->get_variable()->get_variable_class().iom_spec != variable_input_type &&
                element->is_initialized() &&
                element->get_scalar_initializer()->node_type == hl_ast_node_type_operand
                ) {
            if(element->is_scalar()){
                std::shared_ptr<ast_operand> op = std::static_pointer_cast<ast_operand>(element->get_scalar_initializer());
                if (op->get_type() == var_type_float_const || op->get_type() == var_type_int_const){
                    tracker.add_constant(element->get_name(), op, instr_idx, {0});
                    return true;
                }
            } else {
                auto array_init = element->get_array_initializer();
                for(uint32_t i = 0; i<array_init.size(); i++){
                    std::shared_ptr<ast_operand> op = std::static_pointer_cast<ast_operand>(array_init[i]);
                    if (op->get_type() == var_type_float_const || op->get_type() == var_type_int_const){
                        tracker.add_constant(element->get_name(), op, instr_idx, {i});
                    }
                }
                return true;
            }

        }

        return false;
    }

    bool constant_propagation::map_constants(const std::shared_ptr<ast_expression> &element, int instr_idx) {


        if(element->get_type() == ast_expression::ASSIGN && !element->assignment_reads_lhs()){
            std::shared_ptr<ast_operand> lhs = std::static_pointer_cast<ast_operand>(element->get_lhs().value());
            analyze_assignment(element, instr_idx);
            if(
                    !lhs->get_contiguity()
                    ){
                if(element->get_rhs()->node_type == hl_ast_node_type_operand){
                    std::shared_ptr<ast_operand> op = std::static_pointer_cast<ast_operand>(element->get_rhs());
                    std::shared_ptr<ast_operand> target = std::static_pointer_cast<ast_operand>(element->get_lhs().value());
                    return map_constants(op, target, instr_idx);
                }
            }
        }
        return false;
    }


    bool constant_propagation::map_constants(const std::shared_ptr<ast_operand> &op, const std::shared_ptr<ast_operand> &target, int instr_idx) {
        if(op->get_type() == var_type_float_const || op->get_type() == var_type_int_const){
            if(target->is_scalar()){
                tracker.add_constant(target->get_name(), op, instr_idx, {0});
            } else {
                std::vector<uint32_t > indices = get_index_array(target);
                if(!indices.empty()){
                    tracker.add_constant(target->get_name(), op, instr_idx, indices);
                }
            }
            auto var_class = target->get_variable()->get_variable_class();
            if( var_class.iom_spec != variable_memory_type && var_class.iom_spec != variable_output_type){
                return true;
            } else {
                return false;
            }
        }
        return false;
    }

    std::vector<uint32_t> constant_propagation::get_index_array(const std::shared_ptr<ast_operand> &target) {
        std::vector<uint32_t> indices = {};
        for(auto &item: target->get_array_index()){
            if(item->node_type == hl_ast_node_type_operand){
                if(std::static_pointer_cast<ast_operand>(item)->get_variable()->is_constant()){
                    indices.push_back(std::static_pointer_cast<ast_operand>(item)->get_int_value());
                }
            }
        }
        if(indices.size() == target->get_array_index().size()){
            return indices;
        } else {
            return {};
        }
    }



    void constant_propagation::analyze_assignment(const std::shared_ptr<ast_expression> &element, int instr_idx) {
        std::shared_ptr<ast_operand> lhs = std::static_pointer_cast<ast_operand>(element->get_lhs().value());

        if(needs_termination(element, instr_idx)){
            if(!lhs->get_array_index().empty()){
                if(lhs->get_array_index()[0]->node_type != hl_ast_node_type_operand){
                    if(auto terminated = tracker.terminate_all_constant_ranges(lhs->get_name(), instr_idx+1); !terminated){
                        report(std::move(terminated).error());
                    }
                } else{
                    std::vector<uint32_t> indices = get_index_array(lhs);
                    if(!indices.empty()){
                        if(auto terminated = tracker.terminate_constant_range(lhs->get_name(), instr_idx+1, indices); !terminated){
                            report(std::move(terminated).error());
                        }
                    }
                }
            } else {
                if(auto terminated = tracker.terminate_constant_range(lhs->get_name(), instr_idx+1, {0}); !terminated){
                    report(std::move(terminated).error());
                }
            }
        }
    }


    bool constant_propagation::needs_termination(const std::shared_ptr<ast_expression> &element, int instr_idx) {
        bool needs_termination = false;
        bool analyze_rhs;
        auto dest = std::static_pointer_cast<ast_operand>(element->get_lhs().value());

        if(dest->get_variable()->get_type() == var_type_array){
            std::vector<uint32_t> indices = get_index_array(dest);
            if(!indices.empty()){
                analyze_rhs = tracker.is_constant(dest->get_name(), instr_idx, {indices});
            } else {
                analyze_rhs = false;
            }

        } else {
            analyze_rhs = tracker.is_constant(dest->get_name(), instr_idx, {0});
        }

        if(analyze_rhs){
            if(element->get_rhs()->node_type != hl_ast_node_type_operand){
                // ONLY OPERANDS CAN BE CONSTANT, THUS TERMINATE THE RANGE
                needs_termination = true;
            } else {
                if(!std::static_pointer_cast<ast_operand>(element->get_rhs())->get_variable()->is_constant()){
                    // TERMINATE THE RANGE AS THE ASSIGNMENT IS NOT CONSTANT
                    needs_termination = true;
                }
            }
        }
        return needs_termination;
    }
}

