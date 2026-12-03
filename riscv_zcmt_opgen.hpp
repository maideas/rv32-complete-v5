/*******************************************************************************
 * RISC-V Zcmt Random Opcode Generator
 *
 * Generates valid, random Zcmt (compressed table jump) 16-bit
 * instructions: CM.JT covers the full index range 0-31, CM.JALT the
 * full range 32-255. All 256 index values are legal encodings; the
 * jump-table base comes from the jvt CSR, not the encoding.
 ******************************************************************************/

#ifndef RISCV_ZCMT_OPGEN_HPP
#define RISCV_ZCMT_OPGEN_HPP

#include <cstdint>
#include <random>
#include <vector>

namespace riscv {
namespace zcmt {
namespace opgen {

// ============================================================================
// Random Number Generator
// ============================================================================

class RNG {
    std::mt19937 gen;
    
public:
    explicit RNG(uint32_t seed = std::random_device{}()) : gen(seed) {}
    
    void seed(uint32_t s) { gen.seed(s); }
    
    // Random in range
    uint32_t range(uint32_t lo, uint32_t hi) {
        return std::uniform_int_distribution<uint32_t>(lo, hi)(gen);
    }
    
    bool chance(double p = 0.5) {
        return std::uniform_real_distribution<double>(0.0, 1.0)(gen) < p;
    }
};

// ============================================================================
// Instruction Encoders
// ============================================================================

// CM.JT: 101 | 000 | 000 | index[4:0] | 10   (index 0-31)
inline uint16_t gen_cm_jt(RNG& rng) {
    uint16_t instr = 0b10;
    instr |= (rng.range(0, 31) & 0x1F) << 2;
    instr |= 0b000 << 10;
    instr |= 0b101 << 13;
    return instr;
}

// CM.JALT: 101 | 000 | index[7:0] | 10   (index 32-255)
inline uint16_t gen_cm_jalt(RNG& rng) {
    uint16_t instr = 0b10;
    instr |= (rng.range(32, 255) & 0xFF) << 2;
    instr |= 0b000 << 10;
    instr |= 0b101 << 13;
    return instr;
}

// ============================================================================
// Instruction Type Enum
// ============================================================================

enum class InstrType {
    CM_JT,
    CM_JALT,
    COUNT
};

// Bit for a type in the enable mask
constexpr uint64_t type_bit(InstrType t) { return 1ull << static_cast<unsigned>(t); }

// Named instruction-group masks
namespace groups {
    constexpr uint64_t ALL = ~0ull;
}

// ============================================================================
// Opcode Generator Class
// ============================================================================

class OpcodeGenerator {
public:
    using GeneratorFunc = uint16_t(*)(RNG&);
    
private:
    RNG rng;
    uint64_t enabled_ = groups::ALL;   // per-instruction-type enable mask
    
    static constexpr GeneratorFunc generators[] = {
        gen_cm_jt,
        gen_cm_jalt
    };
    
    static constexpr size_t NUM_INSTR_TYPES = static_cast<size_t>(InstrType::COUNT);
    static constexpr uint64_t VALID_MASK = (1ull << NUM_INSTR_TYPES) - 1;

public:
    explicit OpcodeGenerator(uint32_t seed = std::random_device{}()) : rng(seed) {}
    
    void seed(uint32_t s) { rng.seed(s); }

    // Enable-mask configuration (see rv32i opgen); default ALL is
    // seed-stable, an empty mask is legalized back to ALL.
    void enable_group(uint64_t group_mask, bool on = true) {
        if (on) enabled_ |= group_mask; else enabled_ &= ~group_mask;
    }
    void enable(InstrType t, bool on = true) {
        if (on) enabled_ |= type_bit(t); else enabled_ &= ~type_bit(t);
    }
    bool is_enabled(InstrType t) const { return (enabled_ & type_bit(t)) != 0; }

    // Generate a specific instruction type (ignores the enable mask)
    uint16_t generate(InstrType type) {
        return generators[static_cast<size_t>(type)](rng);
    }
    
    // Generate a random Zcmt instruction, uniformly over the ENABLED types
    uint16_t generate_random() {
        uint64_t m = enabled_ & VALID_MASK;
        if (m == 0) m = VALID_MASK;
        if (m == VALID_MASK) {
            size_t idx = rng.range(0, NUM_INSTR_TYPES - 1);
            return generators[idx](rng);
        }
        for (;;) {
            size_t idx = rng.range(0, NUM_INSTR_TYPES - 1);
            if ((m >> idx) & 1ull) return generators[idx](rng);
        }
    }
    
    // Generate N random instructions
    std::vector<uint16_t> generate_sequence(size_t n) {
        std::vector<uint16_t> result;
        result.reserve(n);
        for (size_t i = 0; i < n; i++) {
            result.push_back(generate_random());
        }
        return result;
    }
    
    // Get instruction name
    static const char* instr_name(InstrType type) {
        static const char* names[] = {
            "CM.JT",
            "CM.JALT"
        };
        return names[static_cast<size_t>(type)];
    }
};

// Static member definitions
constexpr OpcodeGenerator::GeneratorFunc OpcodeGenerator::generators[];

// ============================================================================
// Convenience Functions
// ============================================================================

inline uint16_t generate_random_opcode(uint32_t seed = std::random_device{}()) {
    OpcodeGenerator gen(seed);
    return gen.generate_random();
}

inline std::vector<uint16_t> generate_random_opcodes(size_t n, uint32_t seed = std::random_device{}()) {
    OpcodeGenerator gen(seed);
    return gen.generate_sequence(n);
}

} // namespace opgen
} // namespace zcmt
} // namespace riscv

#endif // RISCV_ZCMT_OPGEN_HPP
