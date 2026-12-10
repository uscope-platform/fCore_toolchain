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


#include "emulator/v2/backend/executor/gp_executor.hpp"

#include <cmath>

namespace fcore::emulator_v2{

    // The multiplier and the reciprocal of the core flush denormals, the adder keeps them. A denormal operand is a zero
    // with its sign, and so is a result below the smallest normal number
    namespace {
        float flush_denormal(float value) {
            return std::fpclassify(value) == FP_SUBNORMAL ? std::copysign(0.0f, value) : value;
        }

        // the adder and the multiplier of the core give this for every NaN, whatever the bits of the operands, while the
        // host would carry the ones of an operand over
        constexpr uint32_t core_nan = 0x7fc00000;
    }

    result<uint32_t> gp_executor::execute_add(uint32_t a, uint32_t b) {
        auto op_a = uint32_to_float(a);
        auto op_b = uint32_to_float(b);
        auto res = op_a + op_b;
        if(std::isnan(res)) return core_nan;
        return float_to_uint32(res);
    }

    result<uint32_t> gp_executor::execute_sub(uint32_t a, uint32_t b) {
        auto op_a = uint32_to_float(a);
        auto op_b = uint32_to_float(b);
        auto res = op_a - op_b;
        if(std::isnan(res)) return core_nan;
        return float_to_uint32(res);
    }

    result<uint32_t> gp_executor::execute_mul(uint32_t a, uint32_t b) {
        auto op_a = flush_denormal(uint32_to_float(a));
        auto op_b = flush_denormal(uint32_to_float(b));
        auto res = op_a * op_b;
        if(std::isnan(res)) return core_nan;
        // whether the result is too small is decided as if the exponent had no lower limit: the product is exact in a
        // double, and the scale keeps its rounding to a float away from the denormals
        const auto scaled = static_cast<float>(static_cast<double>(op_a) * static_cast<double>(op_b) * 0x1p100);
        if(std::fabs(scaled) < 0x1p-26f) res = std::copysign(0.0f, res);
        return float_to_uint32(res);
    }

    result<uint32_t> gp_executor::execute_rec(uint32_t a) {
        auto op_a = flush_denormal(uint32_to_float(a));
        // the reciprocal has a NaN of its own, with the sign of the operand
        if(std::isnan(op_a)) return (a & 0x80000000) | 0x7f800001;
        auto res = 1.0f/op_a;
        // the reciprocal of anything bigger than 2^126 is below the smallest normal number
        if(std::fabs(op_a) > 0x1p126f) res = std::copysign(0.0f, op_a);
        return float_to_uint32(res);
    }

    result<uint32_t> gp_executor::execute_fti(uint32_t a) {
        // as the core: to the nearest integer with ties to even, saturating when out of range, a NaN gives the
        // smallest integer
        auto op_a = uint32_to_float(a);
        if(std::isnan(op_a) || op_a < -2147483648.0f) return static_cast<uint32_t>(INT32_MIN);
        if(op_a >= 2147483648.0f) return static_cast<uint32_t>(INT32_MAX);
        return static_cast<uint32_t>(static_cast<int32_t>(std::nearbyint(op_a)));
    }

    result<uint32_t> gp_executor::execute_itf(uint32_t a) {
        int32_t singed_a;
        if (a > INT32_MAX) {
            singed_a = static_cast<int32_t>(a - UINT32_MAX - 1);
        } else {
            singed_a = static_cast<int32_t>(a);
        }
        float op_a = singed_a;

        return float_to_uint32(op_a);
    }

    uint32_t gp_executor::float_to_uint32(float f) {
        return std::bit_cast<uint32_t, float>(f);
    }

    float gp_executor::uint32_to_float(uint32_t u) {
        return std::bit_cast<float, uint32_t>(u);
    }
}
