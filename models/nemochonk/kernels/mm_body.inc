// models/nemochonk/kernels/mm_body.inc - the matmul computation in ONE body, shared by the CPU backend
// (mm_cpu.cpp) and the CUDA/HIP kernels (mm.cu): every function here is portable C++, and the NC_DEVICE
// macro makes it a device function under nvcc / hipcc and a plain inline under g++.  A dot's op order
// is therefore the same on every backend; only the loop / launch structure around it is per backend.
//
// Included exactly once per translation unit, after mm.hpp.  Not a header on its own.
//
// The op order mirrors tools/nemochonk/ref.py's mm() (llama.cpp 3ea58b12's mul_mat on the CPU): the
// activations rounded per the weight's type, the weight dequantised exactly as stored, the dot
// accumulated in double and rounded to f32 once.  The conversions and the Q8_0 activation rounding
// live in quant_body.inc (bit-exact with ref/fixture.hpp and ggml).

#include "quant_body.inc"

#include <cstddef>

namespace nemochonk::kernels {

// One weight element of row `p` (the row's base), element k: dequantised exactly as stored.
NC_DEVICE float mm_deq(const void* p, MmWeight w, size_t k) {
    if (w == MmWeight::F32) return ((const float*) p)[k];
    if (w == MmWeight::BF16) return nc_bf16_to_f32(((const uint16_t*) p)[k]);
    const uint8_t* blk = (const uint8_t*) p + (k / 32) * 34;
    uint16_t dh;
    std::memcpy(&dh, blk, 2);
    return (float) (int8_t) blk[2 + (k % 32)] * nc_f16_to_f32(dh);
}

// One activation element as the matmul sees it: rounded per the weight's type (the NC BAR's
// gguf.q8_0_act for the quantised path).  The Q8_0 block's amax is recomputed per element - the
// block is 32 hot floats; hoisting it is a tuning step (N0.11), the values are the same.
NC_DEVICE float mm_act_at(const float* xrow, size_t k, MmAct act) {
    if (act == MmAct::None) return xrow[k];
    if (act == MmAct::BF16) return nc_round_bf16(xrow[k]);
    const size_t b = k / 32;
    float amax = 0.0f;
    for (int j = 0; j < 32; ++j) amax = fmaxf(amax, fabsf(xrow[b * 32 + j]));
    const float dh = nc_f16_to_f32(nc_f32_to_f16(amax / 127.0f));
    const float id = amax != 0.0f ? 127.0f / amax : 0.0f;
    return dh != 0.0f ? std::nearbyint(xrow[k] * id) * dh : 0.0f;
}

// One output element: the dot of the W row and the activation row, double accumulate, f32 once.
NC_DEVICE float mm_dot(const void* Wrow, MmWeight w, const float* xrow, size_t in, MmAct act) {
    double acc = 0.0;
    for (size_t k = 0; k < in; ++k)
        acc += (double) mm_deq(Wrow, w, k) * (double) mm_act_at(xrow, k, act);
    return (float) acc;
}

// The squared ReLU's per-element parts (ref.py's relu2_clamp, f32 ops in ggml's order):
// scale(tanh(x / limit), limit), relu, sqr.  limit is the family's pinned 16.
NC_DEVICE float mm_relu2_clamp_f(float x, float limit) {
    x = std::tanh(x * (1.0f / limit)) * limit;
    x = fmaxf(x, 0.0f);
    return x * x;
}

}  // namespace nemochonk::kernels