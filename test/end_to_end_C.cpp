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

#include <fstream>

#include <gtest/gtest.h>
#include "fcore_cc.hpp"
#include "data_structures/instruction_stream/instruction_stream.hpp"

using namespace fcore;

TEST(EndToEndC, fcore_cc) {

    std::vector<std::string> file_content = {R""""(
    int main(){
        int a = 4.0*5.0+6.0;
        // b = 1.0*2.0+7.0;
    }
    )""""};

    std::vector<std::string> includes;

    std::map<std::string, core_iom> dma_map;
    dma_map["a"] = {core_iom_output, {10}};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result = compiler.get_executable();

    std::vector<uint32_t> gold_standard = {0x50002, 0xc, 0x1000a, 0xc, 0xc, 0x26, 1104150528, 0, 0, 0xc};
    ASSERT_EQ(result, gold_standard);
}

TEST(EndToEndC, end_to_end_intrinsics) {

    std::vector<std::string> file_content = {R""""(
    int main(){
        float b = itf(a);
        float c = satp(a, 100.0);
        float d = popcnt(a);
        bset(a, r31, r1);
    }
    )""""};

    std::vector<std::string> includes;

    std::map<std::string, core_iom> dma_map;
    dma_map["a"] = {core_iom_input, {10}};
    
    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    auto result = compiler.get_executable();

    std::vector<uint32_t> gold_standard = {0xd0002, 0xc, 0x1000A, 0xc, 0xc, 0x1024,0, 0, 0x46,0x42C80000,0, 0x61030, 0x1033, 0, 0x2f836, 0x0, 0x0, 0xc};
    ASSERT_EQ(result, gold_standard);
}

TEST(EndToEndC, exceptionHandling) {

    std::vector<std::string> file_content = {R""""(
    int main(){
        float v_cells;
        float v_arms = 0;

        for(int i = 0; i<2; ++i){
            int idx_l = 10+i;
            v_arms += "v_cells[idx_l]";
        }
    }
    )""""};

    std::vector<std::string> includes;

    std::map<std::string, core_iom> dma_map;
    dma_map["v_cells"] = {core_iom_input, {59}};
    dma_map["v_arms"] = {core_iom_output, {60,61}};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    auto compilation = compiler.compile(1);
    ASSERT_FALSE(compilation);

    EXPECT_EQ(compilation.error().code, error_code::not_supported);
    ASSERT_EQ(compilation.error().message, "Strings are not supported by the fCore toolchain");
}

TEST(EndToEndC, json_writing) {

    std::vector<std::string> file_content = {R""""(
    int main(){
        float b = itf(a);
        float c = satp(a, 100.0);
        float d = popcnt(a);
        bset(a, r31, r1);
    }
    )""""};

    std::vector<std::string> includes;

    std::string test_json = "/tmp/e2e_c_json_test.json";

    std::map<std::string, core_iom> dma_map;
    dma_map["a"] = {core_iom_input, {10}};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    compiler.write_json(test_json);

    nlohmann::json out;
    std::ifstream check_stream(test_json);

    check_stream >> out;

    std::vector<uint32_t> compile_result = out["compiled_program"];

    std::vector<uint32_t> gold_standard = {0xd0002, 0xc, 0x1000A, 0xc, 0xc, 0x1024,0, 0, 0x46,0x42C80000, 0, 0x61030, 0x1033, 0, 0x2f836, 0x0, 0x0, 0xc};

    std::filesystem::remove(test_json);

    ASSERT_EQ(gold_standard, compile_result);
}

TEST(EndToEndC, iom) {

    std::vector<std::string> file_content = {R""""(
        int main(int arg1, float arg2){

            int a;
            int b;
            int c;

            c = a + b;

            int test = c*5.0/6.0;
        }
    )""""};

    std::vector<std::string> includes;
    

    std::map<std::string, core_iom> dma_map;
    dma_map["a"] = {core_iom_memory, {1}};
    dma_map["b"] = {core_iom_input, {2}};
    dma_map["c"] = {core_iom_memory, {4}};
    dma_map["test"] = {core_iom_output, {10}};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x160005, 0xc, 0x3f0001,0x10002, 0x3e0004, 0x3000A, 0xc, 0xc, 0x7c0fe1,
        0x26, 0x40A00000, 0, 0, 0, 0, 0x40fc3, 0x26, 0x3e2aaaab, 0, 0, 0, 0, 0x60843, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);
}

TEST(EndToEndC, conditional) {
    std::vector<std::string> file_content = {R""""(
    int main(){
        int i = 3.0;


        if( i == 0){
            int a = 2.0;
        } else
            int a = 3.0;

        int test  = i + a;
    }
    )""""};

    std::vector<std::string> includes;

    std::map<std::string, core_iom> dma_map;
    dma_map["test"] = {core_iom_output, {7}};

    
    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x50002, 0xc, 0x10007, 0xc, 0xc, 0x26, 0x40C00000, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);
}

TEST(EndToEndC, loop) {
    std::vector<std::string> file_content = {R""""(
        int add (int a, int b){
            return a+b;
        }

        int main(){

            int h[4];

            int k[4];
            int b[4];
            int j;
            #pragma output(j, r15);

            for(int i = 0+2; i+1<5; ++i){
                if(3<5){
                    b[i] = add(h[i], k[i]);
                }
            }
        }
    )""""};

    std::vector<std::string> includes;

    std::map<std::string, core_iom> dma_map;
    dma_map["h"] = {core_iom_input, {1,2,3,4}};
    dma_map["k"] = {core_iom_input, {5,6,7,8}};
    dma_map["b"] = {core_iom_output, {9,10,11,12}};


    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x90007, 0xc,
        0x10003, 0x20004, 0x30007,0x40008,  0x5000B, 0x1000c, 0xc, 0xc,
        0xa1821, 0x22041, 0, 0, 0, 0, 0, 0, 0xc};

   ASSERT_EQ(gold_standard, result);
}

TEST(EndToEndC, nested_loop) {

    std::vector<std::string> file_content = {R""""(
        int add (int a, int b){
            return a+b;
        }

        int main(){
            int h[4];
            int a[4];
            int c[4];

            for(int i = 2; i<4; ++i)
                for(int x = 0; x<2; ++x){
                    c[i] = h[i] + a[x];
                }
        }
    )""""};

    std::vector<std::string> includes;

    std::map<std::string, core_iom> dma_map;
    dma_map["h"] = {core_iom_input, {1,2,3,4}};
    dma_map["a"] = {core_iom_input, {5,6,7,8}};
    dma_map["c"] = {core_iom_output, {9,10,11,12}};


    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = { 0xB0007, 0xc, 0x30003, 0x40004,0x10005, 0x20006, 0x5000B, 0x3000c, 0xc, 0xc,
        0xa0861, 0xa1061, 0x60881, 0x61081, 0, 0, 0, 0, 0, 0, 0xc};

     ASSERT_EQ(gold_standard, result);
}

TEST(EndToEndC, array_initialization) {
    std::vector<std::string> file_content = {R""""(
    int main(){
        float c;
        int a[2][2][3] = {
                {
                    {0.0, 1.0, 2.0},
                    {3.0, 4.0, 5.0}
                },
                {
                    {6.0, 7.0, 8.0},
                    {9.0, 10.0, 11.0}
                }
        };
        int b[2] = {2.0, 2.0};
        a[1][0][0] = a[1][1][2]*c;
        b[1] = a[1][0][0]*c;

    }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["c"] = {core_iom_input, {7}};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x120002, 0xc,0x10007, 0xc, 0xc, 0x46, 0x41300000, 0, 0x60843,
        0, 0, 0, 0, 0, 0, 0x40863, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);
}

TEST(EndToEndC, array_initialization_through_function) {

    std::vector<std::string> file_content = {R""""(
        float add_first(float mem_1[2][2][3], float mem_2[7]){
            return mem_1[0][0][1] + mem_2[1];
        }


        int main(){
            int a[2][2][3] = {{{0.0, 1.0, 2.0}, {3.0, 4.0, 5.0}},{{6.0, 7.0, 8.0}, {9.0, 10.0, 11.0}}};
            int b[7] = {2.0, 2.0, 2.0, 2.0, 2.0, 2.0, 2.0};

            float c = add_first(a, b);
        }
    )""""};

    std::vector<std::string> includes;

    std::map<std::string, core_iom> dma_map;
    dma_map["c"] = {core_iom_output, {18}};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x50002, 0xc, 0x10012, 0xc, 0xc, 0x26, 0x40400000, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);
}

TEST(EndToEndC, constant_argument_inlining) {
    std::vector<std::string> file_content = {R""""(
        float add_first(float mem_1[2][2][3], float mem_2[7], int i){
            return mem_1[0][0][i] + mem_2[i];
        }


        int main(){
            int a[2][2][3] = {
                    {
                        {0.0, 1.0, 2.0}, {3.0, 4.0, 5.0}
                    },
                    {
                        {6.0, 7.0, 8.0}, {9.0, 10.0, 11.0}
                    }
            };
            int b[7] = {2.0, 2.0, 2.0, 2.0, 2.0, 2.0, 2.0};


            float c = add_first(a, b, 1);
        }
    )""""};

    std::vector<std::string> includes;

    std::map<std::string, core_iom> dma_map;
    dma_map["c"] = {core_iom_output, {18}};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x50002, 0xc, 0x10012, 0xc, 0xc, 0x26, 0x40400000, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);
}

TEST(EndToEndC, array_io_definition) {

    std::vector<std::string> file_content = {R""""(
    int main(){
        float a[2];
        float b = a[0] + a[1];
        float c[2];
        c[0] = a[0] + a[1];
        c[1] = a[0] - a[1];
        float d[2];
        d[0] = a[0] * a[1];
        d[1] = a[0] * b;
    }
    )""""};

    std::vector<std::string> includes;

    std::map<std::string, core_iom> dma_map;
    dma_map["a"] = {core_iom_input, {4,7}};
    dma_map["b"] = {core_iom_output, {3}};
    dma_map["c"] = {core_iom_output, {8,9}};
    dma_map["d"] = {core_iom_memory, {10,11}};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0xF0008, 0xc, 0x30003,0x10004,0x20007,0x40008,0x50009,0x3f000A,0x3e000B,
        0xc, 0xc, 0x61021, 0x81021, 0xa1022, 0x7e1023, 0, 0, 0, 0x7c1823, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);
}

TEST(EndToEndC, multidimensional_array_io_definition) {
    std::vector<std::string> includes;

    std::vector<std::string> file_content = {R""""(
    int main(){

        float a[2];
        float b = a[0] + a[1];
        float c[2][2];
        c[0][0] = a[0] + a[1];
        c[1][0] = a[0] - a[1];
        c[0][1] =  a[0] + a[1];
        c[1][1] = a[0] - a[1];
        float d[2][2];
        d[0][0] = a[0] * a[1];
        d[1][0] = a[0] * b;
        d[0][1] = a[0] * a[1];
        d[1][1] = a[0] * b;
    }
    )""""};


    std::map<std::string, core_iom> dma_map;
    dma_map["a"] = {core_iom_input, {4,7}};
    dma_map["c"] = {core_iom_output, {8,9,10,11}};
    dma_map["d"] = {core_iom_memory, {12,13,16,18}};


    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x11000B,  0xc, 0x10004, 0x20007, 0x40008, 0x60009, 0x5000A, 0x7000B,
        0x3f000C, 0x3E000D, 0x3d0010,0x3c0012,  0xc, 0xc, 0x61021, 0x81021, 0xa1022, 0xc1021, 0xe1022,
        0x7e1023, 0, 0x7a1823, 0x7c1023, 0x781823, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);
}

TEST(EndToEndC, iom_initialization){

    std::vector<std::string> includes;

    std::vector<std::string> file_content = {R""""(
    int main(){
        float c[2][2] = {{1.0,2.0},{3.0,4.0}};
        float b = c[0][0] + c[1][0];
    }
    )""""};


    std::map<std::string, core_iom> dma_map;
    dma_map["c"] = {core_iom_output, {8,9,10,11}};
    dma_map["b"] = {core_iom_output, {20}};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0xd0006, 0xc, 0x10008, 0x20009, 0x3000A, 0x4000B,
        0x50014, 0xc, 0xc, 0x26,0x3F800000,0x46, 0x40000000, 0x66, 0x40400000, 0x86, 0x40800000,
        0xa6, 0x40800000, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);
}

TEST(EndToEndC, test_move){

    std::vector<std::string> includes;

    std::vector<std::string> file_content = {R""""(
    int main(int arg1, float arg2){

        int a;
        int test = a;
    }
    )""""};


    std::map<std::string, core_iom> dma_map;
    dma_map["a"] = {core_iom_input, {1}};
    dma_map["test"] = {core_iom_output, {10}};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x40003, 0xc, 0x10001, 0x2000a, 0xc, 0xc, 0x4002e, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);
}

TEST(EndToEndC, test_complex_normalization){

    std::vector<std::string> includes;

    std::vector<std::string> file_content = {R""""(
        int main(int arg1, float arg2){

            int a;
            int b;
            int test;

            test += a*17.0*(b+5.0);

        }
    )""""};


    std::map<std::string, core_iom> dma_map;
    dma_map["a"] = {core_iom_input, {1}};
    dma_map["b"] = {core_iom_input, {2}};
    dma_map["test"] = {core_iom_memory, {10}};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x1D0004, 0xc, 0x10001,0x20002,0x3f000a, 0xc, 0xc, 0x66,
        0x40A00000, 0, 0x81841, 0x46, 0x41880000, 0, 0x61023, 0,0,0,0,0,0, 0x22063, 0,0,0,0,0,0,
        0x7e0fe1, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);
}

TEST(EndToEndC, register_allocation){

    std::vector<std::string> includes;

    std::vector<std::string> file_content = {R""""(
    int main(){
        int a;

        int test = a*17.0;
    }
    )""""};


    std::map<std::string, core_iom> dma_map;
    dma_map["a"] = {core_iom_input, {1}};
    dma_map["test"] = {core_iom_memory, {10}};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0xB0003, 0xc,0x10001,0x3f000a, 0xc, 0xc, 0x46, 0x41880000,0,
        0x7e1023, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);
}

TEST(EndToEndC, function_inlining_expression) {

    std::vector<std::string> includes;

    std::vector<std::string> file_content = {R""""(
        float integrate(float in, float Ts, float memory) {
            float out = memory+Ts*in;

            out = satn(out, -150.0);
            out = satp(out, 150.0);
            return out;
        }

        int main(){
            int test_in;
            float in_1 = 5.0;
            float integ;
            float test_out = integrate(test_in*in_1, 1e-5, integ);
            return 0;
        }
    )""""};

    std::map<std::string, core_iom> dma_map;
    dma_map["test_in"] = {core_iom_input, {25}};
    dma_map["integ"] = {core_iom_memory, {6}};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {
        0x1e0003, 0xc,  0x3f0006, 0x10019, 0xc, 0xc, 0x46, 0x3851B717, 0, 0x61023,
        0, 0, 0, 0, 0, 0, 0x21fe1, 0x46, 0xC3160000, 0, 0, 0, 0, 0x21031, 0, 0x46,
        0x43160000, 0, 0x21030, 0, 0, 0, 0x4002e, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, essential_variable_initialization) {

    std::vector<std::string> includes;

    std::vector<std::string> file_content = {R""""(
    int main(){

        int test_in;

        float test_out;


        float test_var = 1.0;
        int factor_1 = test_var <= test_in;

        test_var=test_var+test_in;

        test_out = test_var;
        return 0;
    }
    )""""};

    std::map<std::string, core_iom> dma_map;
    dma_map["test_in"] = {core_iom_input, {25}};
    dma_map["test_out"] = {core_iom_output, {5}};
    dma_map["test_var"] = {core_iom_output, {7}};
    dma_map["factor_1"] = {core_iom_output, {6}};

    fcore_cc compiler(file_content, includes);
    compiler.set_dma_map(dma_map);
    compiler.enable_logging();
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();

    //TODO:test var viene caricato due volte
    std::vector<uint32_t> gold_standard = {0x130005, 0xc,0x10005,0x30006, 0x50007, 0x10019, 0xc, 0xc, 0x46, 0x3F800000, 0,
                                           0x60849,0, 0x86, 0x3F800000,0, 0xa0881,0,0,0,0,0,0, 0x200ae, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, test_constant_propagation) {

    std::vector<std::string> includes;

    std::vector<std::string> file_content = {R""""(
    int main(){
        int a;
        float switching_cell[2] = {1.0, 1.0};


        switching_cell[0]=switching_cell[0]+a;

        switching_cell[0] = 1.0;
        switching_cell[1] = 1.0;

        switching_cell[1]=switching_cell[1]+a;

    }
    )""""};

    std::map<std::string, core_iom> dma_map;
    dma_map["a"] = {core_iom_input, {5}};
    dma_map["switching_cell"] = {core_iom_memory, {17,18}};


    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0xC0004, 0xc, 0x10005, 0x3e0011,0x3D0012,  0xc, 0xc,
        0x7e6,0x3F800000,0, 0x7c0fe1, 0x7a0fe1, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, negative_leading_sum) {

    std::vector<std::string> file_content = {R""""(
    int main(){
        float a;
        float b;
        float c;

        c = -a*b;
    }
    )""""};


    std::map<std::string, core_iom> dma_map;
    dma_map["a"] = {core_iom_input, {2}};
    dma_map["b"] = {core_iom_input, {3}};
    dma_map["c"] = {core_iom_output, {7}};


    std::vector<std::string> includes;

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0xF0004, 0xc,0x10002,0x20003, 0x10007, 0xc, 0xc, 0x60802,
        0,0,0,0,0,0, 0x21063, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);
}

TEST(EndToEndC, function_vars_mangling) {

    std::vector<std::string> file_content = {R""""(
        int add(int in_1, int in_2){
            int a = in_1*4;
            int b = in_2*2;

            return a+b+in_2;
        }

        int main(){
            int a;
            int b;
            int c = add(b,a);

        }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["b"] = {core_iom_input, {2}};
    dma_map["a"] = {core_iom_input, {1}};
    dma_map["c"] = {core_iom_output, {10}};


    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = { 0x1D0004, 0xc,0x10001,  0x20002,0x3000A ,0xc, 0xc, 0x66, 4, 0, 0x81843,
        0x46, 2, 0, 0x61023, 0, 0, 0, 0, 0, 0, 0x41881, 0, 0, 0, 0, 0, 0, 0x60841, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, constant_merging) {

    std::vector<std::string> file_content = {R""""(
        int main(){

            float a[2];

            float b[2];

            float c = 45.0;
            for(int i =0; i<2; ++i){
                b[i] = a[i]*c;
            }


        }
    )""""};

    std::vector<std::string> includes;

    std::map<std::string, core_iom> dma_map;
    dma_map["a"] = {core_iom_input, {10,11}};
    dma_map["b"] = {core_iom_output, {12,13}};


    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0xC0005, 0xc, 0x1000A,0x2000B,  0x4000C,  0x1000D, 0xc, 0xc,
        0x66, 0x42340000, 0, 0x81823, 0x21843, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, zero_assignment_removal) {

    std::vector<std::string> file_content = {R""""(
        int main(){

            float a;
            float b;
            float c = 0;
            b= a+c;

        }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["a"] = {core_iom_input, {10}};
    dma_map["b"] = {core_iom_output, {12}};


    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x80003, 0xc, 0x1000a, 0x2000c,0xc, 0xc,
        0x40021, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, loop_index_expression) {

    std::vector<std::string> file_content = {R""""(
        int main(){


            float v_cells[20];
            float v_arms[2] = {0.0, 0.0};


            v_arms[1] = 0.0;

            for(int i = 0; i<2; ++i){
                int idx_l = 10+i;
                v_arms[1] += v_cells[idx_l];
            }
        }
    )""""};

    std::vector<std::string> includes;

    std::map<std::string, core_iom> dma_map;
    dma_map["v_cells"] = {core_iom_input, {40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59}};
    dma_map["v_arms"] = {core_iom_output, {60,61}};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x140005, 0xc,0x10032,0x20033, 0x3003C, 0x5003d, 0xc,  0xc, 0x66, 0, 0x86,
        0x0, 0, 0xa0881, 0, 0, 0, 0, 0, 0, 0xa10a1, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, loop_index_expression_multidim) {

    std::vector<std::string> file_content = {R""""(
        int main(){

            float v_cells[5][4];
            float v_arms[2] = {0.0, 0.0};


            v_arms[1] = 0.0; // THESE ARE NOT WORKING WHEN THE LOOP IS USED

            for(int i = 0; i<2; ++i){
                int idx_l = 2+i;
                v_arms[1] += v_cells[idx_l][1];
            }
        }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["v_cells"] = {core_iom_input, {40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59}};
    dma_map["v_arms"] = {core_iom_output, {60,61}};


    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x140005, 0xc, 0x20031,0x10035, 0x3003c, 0x5003d, 0xc, 0xc,
        0x66, 0, 0x86, 0x0, 0, 0xa1081, 0, 0, 0, 0, 0, 0, 0xa08a1, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, contiguos_array_allocation) {

    std::vector<std::string> file_content = {R""""(
    int main(){
        float out_1;
        float out_2;

        float index[2] = {1.0, 1.0};

        int c;
        int a[2];
        a = efi(index, 11);
        out_1 = a[0] + c;
        out_2 = a[1] + 2;
    }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["c"] = {core_iom_input, {2}};
    dma_map["out_1"] = {core_iom_output, {7}};
    dma_map["out_2"] = {core_iom_output, {6}};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {
        0x100004,
        0xc,
        0x10002, 0x30006, 0x20007,
        0xc,
        0xc,
        0x46, 0x3f800000, 0, 0x85855,0x40881, 0x26,0x2,0, 0x608a1,
        0, 0, 0, 0, 0, 0, 0xc
    };

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, efi_load_elimination) {

    std::vector<std::string> file_content = {R""""(
    int main(){
        float theta;

        float s_th;
        float c_th;


        float trig_in[2];

        trig_in[1] = theta;
        trig_in[0] = 0;
        s_th = efi(trig_in, 2);
        s_th = 0.000030518*s_th;
        trig_in[0] = raw(1);
        c_th = efi(trig_in, 2);
    }
    )""""};

    std::vector<std::string> includes;

    std::map<std::string, core_iom> dma_map;
    dma_map["theta"] = {core_iom_input, {1}};
    dma_map["s_th"] = {core_iom_output, {15}};
    dma_map["c_th"] = {core_iom_output, {17}};


    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0xe0004, 0xc, 0x10001, 0x1000f, 0x20011,  0xc, 0xc, 0x6002e,
                                           0x46, 0x0, 0, 0x21055, 0x46,0x38000074, 0, 0x20843, 0x46, 0x1, 0, 0x41055,0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, efi_load_elimination_in_func) {

    std::vector<std::string> file_content = {R""""(

        float sin(float theta){
            float efi_in[2];

            efi_in[0] = 0;
            efi_in[1] = theta;

            float sin_theta = efi(efi_in, 2);
            sin_theta = itf(sin_theta);
            sin_theta = 0.000030518*sin_theta;

            return sin_theta;
        }

        float cos(float theta){

            float efi_in[2];

            efi_in[0] = raw(1);
            efi_in[1] = theta;

            float cos_theta = efi(efi_in, 2);
            return cos_theta;
        }


        int main(){
            float theta;

            float s_th = sin(theta);
            float c_th = cos(theta);

        }
    )""""};

    std::vector<std::string> includes;

    std::map<std::string, core_iom> dma_map;
    dma_map["theta"] = {core_iom_input, {1}};
    dma_map["s_th"] = {core_iom_output, {15}};
    dma_map["c_th"] = {core_iom_output, {17}};


    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x190004, 0xc, 0x10001, 0x2000f, 0x30011, 0xc, 0xc, 0x46, 0x0, 0x6002e, 0x81055,
                                           0x2084, 0x46,0x38000074, 0, 0, 0x82043, 0, 0, 0, 0, 0, 0, 0x4008e, 0x66,1,0x8002e,0x21075, 0x6002e, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, constant_conversion) {

    std::vector<std::string> file_content = {R""""(
        int main(){

            float v_ref=raw(15);
            float v_ref2=14.0;

            float v_err = itf(v_ref);
            float v_err2=fti(v_ref2);
            return 0;
        }
    )""""};

    std::vector<std::string> includes;

    std::map<std::string, core_iom> dma_map;
    dma_map["v_err"] = {core_iom_output, {2}};
    dma_map["v_err2"] = {core_iom_output, {3}};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x70003, 0xC, 0x10002,0x20003,  0xC, 0xc, 0x26, 0x41700000, 0x46, 0xE, 0, 0, 0xC};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, constant_squaring) {

    std::vector<std::string> file_content = {R""""(
    int main(){
        float Ts  = 2e-5;

        float dt = Ts;
        float dt2 = Ts*Ts;
    }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["dt"] = {core_iom_output, {5}};
    dma_map["dt2"] = {core_iom_output, {6}};


    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x70003, 0xc,  0x10005,0x20006, 0xc, 0xc, 0x26, 0x37A7C5AC, 0x46, 0x2FDBE6FE , 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, test_multiple_constant_op) {

    std::vector<std::string> file_content = {R""""(
    int main(){
        float angle_n = 542.0;
        float angle_test = 4.0*angle_n*0.15915494309;
    }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["angle_test"] = {core_iom_output, {5}};


    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x50002, 0xc, 0x10005,0xc, 0xc, 0x26, 0x43AC8622, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, test_constant_expression_output) {

    std::vector<std::string> file_content = {R""""(
    int main(){

        float v_cap = 32.4;
        float v_cap_s =v_cap*59.1715976331;

        float v_out = fti( v_cap_s*1.5);

    }
    )""""};

    std::vector<std::string> includes;

    std::map<std::string, core_iom> dma_map;
    dma_map["v_cap"] = {core_iom_memory, {63}};
    dma_map["v_cap_s"] = {core_iom_output, {22}};
    dma_map["v_out"] = {core_iom_output, {20}};


    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x90004, 0xc, 0x20014, 0x10016, 0x3F003F, 0xc, 0xc, 0x7e6, 0x4201999A, 0x26, 0x44EFA51D,  0x46, 2876 , 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, test_ternary_operator) {

    std::vector<std::string> file_content = {R""""(
    int main(){

        float a;
        int test = a>0? 150.0: 200.0;
        float c = test - 32.0;
    }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["a"] = {core_iom_input, {3}};
    dma_map["c"] = {core_iom_output, {2}};


    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);

    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x130003, 0xc, 0x30002, 0x10003, 0xc, 0xc, 0x40028,
        0, 0x26, 0x43160000, 0x66,  0x43480000, 0, 0x6085b, 0x26, 0x42000000,0, 0x60842,
        0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, test_include) {

    std::vector<std::string> file_content = {R""""(
        int main(){
            float a, b;
            float c = add(a,b);
        }
    )""""};

    std::vector<std::string> include_content = {R""""(
        float add_nested(float a, float b){
            return a + b;
        }


        float add(float a, float b){
            return add_nested(a, b);
        }

    )""""};


    std::map<std::string, core_iom> dma_map;
    dma_map["a"] = {core_iom_input, {3}};
    dma_map["b"] = {core_iom_input, {4}};
    dma_map["c"] = {core_iom_output, {2}};


    fcore_cc compiler(file_content, include_content);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);

    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x80004, 0xc, 0x30002, 0x10003, 0x20004, 0xc, 0xc,
        0x61021, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, test_ternary_return) {

    std::vector<std::string> file_content = {R""""(

        float sign(float in){
            return in>0.0 ? 1.0: -1.0;
        }

        int main(){
            float a;
            float b = sign(a);
        }
    )""""};

    std::vector<std::string> include_content;

    std::map<std::string, core_iom> dma_map;
    dma_map["a"] = {core_iom_input, {3}};
    dma_map["b"] = {core_iom_output, {4}};

    fcore_cc compiler(file_content, include_content);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);

    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0xb0003, 0xc, 0x10003, 0x20004, 0xc, 0xc, 0x40028,
        0, 0x26, 0x3f800000,0x66, 0xbf800000, 0, 0x6085b, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, common_io_space) {

    std::vector<std::string> file_content = {R""""(
        int main(){

            float a;
            float b;
            float c = a+b;
        }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["a"] = {core_iom_input, {10}, true};
    dma_map["b"] = {core_iom_input, {12}, false};
    dma_map["c"] = {core_iom_output, {3}, false};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x80003, 0xc, 0x20003, 0x1000c, 0xc, 0x1000a, 0xc,
        0x840821, 0,0,0, 0,0,0, 0xc};

    ASSERT_EQ(gold_standard, result);

}


TEST(EndToEndC, self_assigned_conditional_select) {

    std::vector<std::string> file_content = {R""""(
        int main(){

            float theta = theta + 500.0;
            float angle_overrange = theta >= 65535.0;
            theta = angle_overrange? 0.0 : theta;
        }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["theta"] = {core_iom_memory, {10}, false};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();


    std::vector<uint32_t> gold_standard = {0x150002, 0xc, 0x3f000A, 0xc, 0xc, 0x26, 0x43fa0000, 0, 0x7e0fe1,
        0x26, 0x477FFF00, 0, 0, 0, 0, 0x5f829, 0, 0x0, 0, 0x7e005b, 0, 0, 0x7e004e,0,0, 0xc};

    ASSERT_EQ(gold_standard, result);

}


TEST(EndToEndC, uninitialized_variable) {

    std::vector<std::string> file_content = {R""""(
        int main(){
            float gain;
            float k = gain*2.0;
        }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["k"] = {core_iom_memory, {10}, false};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    auto compilation = compiler.compile(1);
    ASSERT_FALSE(compilation);
    std::string reference_error = "ERROR: Variable 'gain' is used before initialization";
    ASSERT_EQ(reference_error, compilation.error().message);

}


TEST(EndToEndC, struct_propagation) {

    std::vector<std::string> file_content = {R""""(
            struct parameters{
                float gain;
                float phase;
            };

            float test(float err, struct parameters p){
                return err*p.gain + p.phase;
            }

            void main(){

                struct parameters params = {4.0, 1.0};
                float in;
                float out = test(in, params);
            }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["in"] = {core_iom_input, {10}, false};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();

    std::vector<uint32_t> gold_standard = {0x120002, 0xc, 0x1000A, 0xc, 0xc, 0x46, 0x40800000, 0, 0x61023,
        0x26, 0x3f800000,0, 0, 0, 0, 0x40861, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}


TEST(EndToEndC, struct_multi_propagation) {

    std::vector<std::string> file_content = {R""""(
            struct parameters{
                float gain;
                float phase;
            };

            float test(float err, struct parameters p){
                return err*p.gain + p.phase;
            }

            float test2(float err, struct parameters p){
                return test(err, p);
            }

            void main(){

                struct parameters params = {4.0, 1.0};
                float in;
                float out = test2(in, params);
            }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["in"] = {core_iom_input, {10}, false};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();

    std::vector<uint32_t> gold_standard = {0x120002, 0xc, 0x1000A, 0xc, 0xc, 0x46, 0x40800000,0, 0x61023,
        0x26, 0x3f800000, 0, 0, 0, 0, 0x40861, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}



TEST(EndToEndC, struct_field_assign) {

    std::vector<std::string> file_content = {R""""(
            struct parameters{
                float gain;
                float phase;
            };

            float test(float err, struct parameters p){
                return err*p.gain + p.phase;
            }

            void main(){

                struct parameters params;
                params.gain = 4.0;
                params.phase = 1.0;
                float in;
                float out = test(in, params);
            }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["in"] = {core_iom_input, {10}, false};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();

    std::vector<uint32_t> gold_standard = {0x120002, 0xc, 0x1000A, 0xc, 0xc, 0x46, 0x40800000, 0, 0x61023,
        0x26, 0x3f800000, 0, 0, 0, 0, 0x40861, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}





TEST(EndToEndC, struct_self_referenced_field_assignment) {

    std::vector<std::string> file_content = {R""""(
            struct parameters{
                float gain;
                float phase;
            };

            float test(float err, struct parameters p){
                return err*p.gain + p.phase;
            }

            void main(){

                struct parameters params;
                params.gain = 4.0;
                params.phase = params.gain/4.0;
                float in;
                float out = test(in, params);
            }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["in"] = {core_iom_input, {10}, false};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();

    std::vector<uint32_t> gold_standard = {0x120002, 0xc, 0x1000A, 0xc, 0xc, 0x46, 0x40800000,0, 0x61023,
        0x26, 0x3f800000, 0, 0, 0, 0, 0x40861, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}



TEST(EndToEndC, struct_nested_self_referenced_field_assignment) {

    std::vector<std::string> file_content = {R""""(
            struct parameters{
                float gain;
                float tmp;
                float phase;
            };

            float test(float err, struct parameters p){
                return err*p.gain + p.phase;
            }

            void main(){

                struct parameters params;
                params.gain = 4.0;
                params .tmp = params.gain/4.0;
                params.phase = params.tmp;
                float in;
                float out = test(in, params);
            }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["in"] = {core_iom_input, {10}, false};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();

    std::vector<uint32_t> gold_standard = {0x120002, 0xc, 0x1000A, 0xc, 0xc, 0x46, 0x40800000,0, 0x61023,
        0x26, 0x3f800000, 0, 0, 0, 0, 0x40861,0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}


TEST(EndToEndC, mult_commutative_constant_evaluation) {

    std::vector<std::string> file_content = {R""""(


            void main(){

                float in;
                float out = 5.0*in*7.0;
            }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["in"] = {core_iom_input, {10}, false};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();

    std::vector<uint32_t> gold_standard = {0xB0002, 0xc, 0x1000A, 0xc, 0xc, 0x46,
        0x420c0000, 0, 0x61023,0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}



TEST(EndToEndC, avoid_commutative_constant_evaluation) {

    std::vector<std::string> file_content = {R""""(


            void main(){

                float in;
                float out = 5.0*(7.0-in);
            }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["in"] = {core_iom_input, {10}, false};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();

    std::vector<uint32_t> gold_standard = {0x120002, 0xc, 0x1000A, 0xc, 0xc, 0x46, 0x40e00000,
        0, 0x60842, 0x26, 0x40a00000, 0, 0, 0, 0, 0x41823, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}


TEST(EndToEndC, add_commutative_constant_evaluation) {

    std::vector<std::string> file_content = {R""""(


            void main(){

                float in;
                float out = 5.0+in+7.0;
            }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["in"] = {core_iom_input, {10}, false};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();

    std::vector<uint32_t> gold_standard = {0xB0002, 0xc, 0x1000A, 0xc, 0xc, 0x46, 0x41400000,
        0, 0x61021, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}


TEST(EndToEndC, add_sub_commutation) {

    std::vector<std::string> file_content = {R""""(


            void main(){

                float in;
                float out = 5.0 + in - 7.0;
            }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["in"] = {core_iom_input, {10}, false};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();

    std::vector<uint32_t> gold_standard = {0xB0002, 0xc, 0x1000A, 0xc, 0xc, 0x46, 0x40000000,
        0, 0x61021, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}




TEST(EndToEndC, sub_add_commutation) {

    std::vector<std::string> file_content = {R""""(


            void main(){

                float in;
                float out = 5.0 - in + 7.0;
            }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["in"] = {core_iom_input, {10}, false};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();

    std::vector<uint32_t> gold_standard = {0xB0002, 0xc, 0x1000A, 0xc, 0xc, 0x46, 0x41400000, 0,
        0x61022, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, csel_crash) {

    std::vector<std::string> file_content = {R""""(

        void main(){
            //inputs
            float i_out, i_load, v_cross, v_in, fault;
            //outputs
            float i_cross, v_out, i_in;


            bool fault_condition = fault != 0;

            v_out = fault_condition ? v_cross : v_in;

        }

    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["i_out"]   = {core_iom_input, {10}, false};
    dma_map["i_load"]  = {core_iom_input, {11}, false};
    dma_map["v_cross"] = {core_iom_input, {12}, false};
    dma_map["v_in"]    = {core_iom_input, {13}, false};
    dma_map["fault"]   = {core_iom_input, {14}, false};
    dma_map["i_cross"] = {core_iom_output, {50}, false};
    dma_map["v_out"]    = {core_iom_output, {50}, false};
    dma_map["i_in"]   = {core_iom_output, {50}, false};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();

    std::vector<uint32_t> gold_standard = {0xb0005, 0xc, 0x2000C, 0x3000D, 0x1000E, 0x10032, 0xc, 0xc,
        0x8002b, 0, 0, 0, 0x6109b, 0, 0, 0x2008e, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, multi_csel_wrong_condition) {

    std::vector<std::string> file_content = {R""""(

        void main(){
            //inputs
            float i_out, i_load, v_cross, v_in, fault;
            //outputs
            float i_cross, v_out, i_in;

            bool fault_condition = fault != 0;

            v_out = fault_condition ? v_cross : v_in;
            i_in = fault_condition ? 0 : v_in;
        }

    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["v_cross"] = {core_iom_input, {12}, false};
    dma_map["v_in"]    = {core_iom_input, {13}, false};
    dma_map["fault"]   = {core_iom_input, {14}, false};
    dma_map["v_out"]    = {core_iom_output, {50}, false};
    dma_map["i_in"]   = {core_iom_output, {51}, false};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();

    std::vector<uint32_t> gold_standard = {0x120006, 0xc,
        0x2000C, 0x3000D, 0x1000E, 0x20032, 0x10033,
        0xc, 0xc,
        0x8002b, 0, 0, 0,  0x2008e, 0, 0, 0x6103b, 0, 0, 0x4002e, 0x6009b, 0, 0, 0x2008e, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}


TEST(EndToEndC, conditional_cselization) {

    std::vector<std::string> file_content = {R""""(


        void main(){

            //inputs
            float i_load, i_out, mode;
            //outputs
            float i_in, i_if, i_else;

            if(mode==0){
                i_in = i_out;
                i_if = 52.5;
            } else {
                i_in = i_load;
                i_else = 52.5;
            }
        }

    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["i_load"] = {core_iom_input, {12}, false};
    dma_map["i_out"]    = {core_iom_input, {13}, false};
    dma_map["mode"]   = {core_iom_input, {14}, false};
    dma_map["i_in"]   = {core_iom_output, {50}, false};
    dma_map["i_if"]   = {core_iom_memory, {51}, false};
    dma_map["i_else"]   = {core_iom_memory, {52}, false};


    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();

    std::vector<uint32_t> gold_standard = {0x1a0007, 0xc, 0x1000C, 0x2000D, 0x3000E, 0x10032, 0x3e0033, 0x3f0034, 0xc, 0xc,
        0x8006a, 0, 0x66, 0x42520000, 0, 0xa008e, 0, 0,  0x7f8bb, 0, 0, 0x7e00ae, 0xa008e,0, 0, 0x7c18bb, 0, 0, 0x7c00ae,
        0x2109b, 0, 0, 0x2008e, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, ternary_in_if) {

    std::vector<std::string> file_content = {R""""(


        void main(){

            //inputs
            float v_cross, v_in, mode, fault;
            //outputs
            float v_out;

            if(mode==0){
                v_out = v_in;
            } else {
                v_out = fault != 0 ? v_cross : v_in;
            }
        }

    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["v_cross"] = {core_iom_input, {12}, false};
    dma_map["v_in"]    = {core_iom_input, {13}, false};
    dma_map["mode"]   = {core_iom_input, {14}, false};
    dma_map["fault"]   = {core_iom_input, {15}, false};
    dma_map["v_out"]   = {core_iom_output, {50}, false};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();

    std::vector<uint32_t> gold_standard = {0x100006, 0xc, 0x3000C, 0x4000D, 0x2000E, 0x1000f, 0x20032, 0xc, 0xc,
        0xa002b, 0, 0, 0, 0x818bb, 0x2004a, 0, 0x0, 0, 0xa203b, 0, 0, 0x4002e, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}


TEST(EndToEndC, common_csel_c_operand) {

    std::vector<std::string> file_content = {R""""(

        void main(){

            float  v_in, v_out, v_cross, fault;

            v_out = fault != 0 ? v_cross : v_in;

        }

    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["v_cross"] = {core_iom_input, {12}, false};
    dma_map["v_in"]    = {core_iom_input, {13}, true};
    dma_map["fault"]   = {core_iom_input, {15}, false};
    dma_map["v_out"]   = {core_iom_output, {50}, false};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();

    std::vector<uint32_t> gold_standard = {0xb0004, 0xc, 0x2000C, 0x1000F, 0x10032, 0xc,0x1000D, 0xc,
        0x6002b, 0, 0, 0, 0x202107b, 0, 0, 0x2006e, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}


TEST(EndToEndC, expression_in_csel_else) {

    std::vector<std::string> file_content = {R""""(

        void main(){

            float mem, in_c;
            if(mem>=1024.0){
                mem = 0;
            } else {
                mem += in_c;
            }
        }

    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["mem"] = {core_iom_memory, {12}, false};
    dma_map["in_c"]    = {core_iom_input, {13}, false};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();

    std::vector<uint32_t> gold_standard = {0x120003, 0xc, 0x3f000c, 0x1000d, 0xc, 0xc,
        0x46, 0x44800000,0, 0x7f849, 0x40fe1, 0, 0, 0, 0, 0, 0, 0x4007b, 0, 0, 0x7e006e, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}

TEST(EndToEndC, end_to_end_no_arg_intrinsic ) {

    std::vector<std::string> file_content = {R""""(



        int main(){

            float a, b;
            nop();
            float c = a + b;
        }

    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["a"] = {core_iom_input, {12}, false};
    dma_map["b"]    = {core_iom_input, {13}, false};
    dma_map["c"]    = {core_iom_output, {14}, false};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(1));
    std::vector<uint32_t> result =  compiler.get_executable();

    std::vector<uint32_t> gold_standard = {0x90004, 0xc, 0x1000c, 0x2000d, 0x3000e, 0xc, 0xc,
        0x0, 0x61021, 0, 0, 0, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);

}
#include "fcore_dis.hpp"

TEST(EndToEndC, multichannel_delay_slots) {

    std::vector<std::string> file_content = {R""""(
        int main(int arg1, float arg2){

            int a;
            int b;
            int c;

            c = a + b;

            int test = c*5.0/6.0;
        }
    )""""};

    std::vector<std::string> includes;


    std::map<std::string, core_iom> dma_map;
    dma_map["a"] = {core_iom_memory, {1}};
    dma_map["b"] = {core_iom_input, {2}};
    dma_map["c"] = {core_iom_memory, {4}};
    dma_map["test"] = {core_iom_output, {10}};

    fcore_cc compiler(file_content, includes);
    compiler.enable_logging();
    compiler.set_dma_map(dma_map);
    ASSERT_TRUE(compiler.compile(2));
    std::vector<uint32_t> result =  compiler.get_executable();



    fcore_dis disassembler(result);

    std::string dbg = disassembler.get_disassembled_program_text();


    std::vector<uint32_t> gold_standard = {0xF0005, 0xc, 0x3f0001,0x10002, 0x3e0004, 0x3000A, 0xc, 0xc, 0x7c0fe1,
        0x26, 0x40A00000, 0,  0, 0x40fc3, 0x26, 0x3e2aaaab, 0, 0, 0x60843, 0, 0, 0, 0xc};

    ASSERT_EQ(gold_standard, result);
}
namespace {
    std::vector<uint32_t> compile_with_output_a(const std::string &source) {
        std::vector<std::string> file_content = {source};
        std::vector<std::string> includes;
        std::map<std::string, core_iom> dma_map;
        dma_map["a"] = {core_iom_output, {10}};

        fcore_cc compiler(file_content, includes);
        compiler.set_dma_map(dma_map);
        auto compiled = compiler.compile(1);
        EXPECT_TRUE(compiled) << compiler.get_errors();
        return compiled ? compiler.get_executable() : std::vector<uint32_t>{};
    }
}

TEST(EndToEndC, integer_literal_in_float_initializer_is_converted) {
    auto implicit = compile_with_output_a("void main(){ float a = 1024; }");
    auto explicit_ = compile_with_output_a("void main(){ float a = 1024.0; }");
    ASSERT_FALSE(explicit_.empty());
    EXPECT_EQ(implicit, explicit_);
}

TEST(EndToEndC, integer_literal_in_float_assignment_is_converted) {
    auto implicit = compile_with_output_a("void main(){ float a = 0.0; a = 3; }");
    auto explicit_ = compile_with_output_a("void main(){ float a = 0.0; a = 3.0; }");
    ASSERT_FALSE(explicit_.empty());
    EXPECT_EQ(implicit, explicit_);
}

TEST(EndToEndC, integer_literal_next_to_float_variable_is_converted) {
    auto implicit = compile_with_output_a("void main(){ float b = 2.5; float a = b * 4 + 1; }");
    auto explicit_ = compile_with_output_a("void main(){ float b = 2.5; float a = b * 4.0 + 1.0; }");
    ASSERT_FALSE(explicit_.empty());
    EXPECT_EQ(implicit, explicit_);
}

TEST(EndToEndC, integer_literal_in_float_array_initializer_is_converted) {
    auto implicit = compile_with_output_a("void main(){ float arr[2] = {1, 2}; float a = arr[1]; }");
    auto explicit_ = compile_with_output_a("void main(){ float arr[2] = {1.0, 2.0}; float a = arr[1]; }");
    ASSERT_FALSE(explicit_.empty());
    EXPECT_EQ(implicit, explicit_);
}

TEST(EndToEndC, integer_literal_in_float_argument_is_converted) {
    auto implicit = compile_with_output_a("float twice(float x){ return x * 2; } void main(){ float a = twice(3); }");
    auto explicit_ = compile_with_output_a("float twice(float x){ return x * 2.0; } void main(){ float a = twice(3.0); }");
    ASSERT_FALSE(explicit_.empty());
    EXPECT_EQ(implicit, explicit_);
}

TEST(EndToEndC, integer_literal_in_float_return_is_converted) {
    auto implicit = compile_with_output_a("float one(){ return 1; } void main(){ float a = one(); }");
    auto explicit_ = compile_with_output_a("float one(){ return 1.0; } void main(){ float a = one(); }");
    ASSERT_FALSE(explicit_.empty());
    EXPECT_EQ(implicit, explicit_);
}

TEST(EndToEndC, integer_literals_in_integer_context_are_untouched) {
    auto implicit = compile_with_output_a("void main(){ int a = 1024; a = a + 3; }");
    ASSERT_FALSE(implicit.empty());
}

TEST(EndToEndC, raw_literal_in_float_initializer_is_not_converted) {
    auto raw = compile_with_output_a("void main(){ float a = raw(1024); }");
    auto converted = compile_with_output_a("void main(){ float a = 1024; }");
    ASSERT_FALSE(raw.empty());
    ASSERT_FALSE(converted.empty());
    EXPECT_NE(raw, converted);
}

TEST(EndToEndC, raw_requires_an_integer_literal) {
    std::vector<std::string> file_content = {"void main(){ float b = 1.0; float a = raw(b); }"};
    std::vector<std::string> includes;
    fcore_cc compiler(file_content, includes);
    EXPECT_FALSE(compiler.compile(1));
}
