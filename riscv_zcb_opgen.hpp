/*******************************************************************************
 * RISC-V Zcb Random Opcode Generator
 *
 * Generates valid, random Zcb (additional compressed) 16-bit instructions
 * with all fields randomized within legal bounds. All generated encodings
 * are canonical: the reserved sub-encodings (quadrant-0 slots 100-111,
 * C.SH with bit6 = 1, the RV64-only C.SUBW/C.ADDW/C.ZEXT.W slots, and the
 * reserved unary codes 110/111) are never produced.
 *
 * Note: C.MUL and the Zbb-dependent unary ops (C.SEXT.B/C.ZEXT.H/C.SEXT.H)
 * are generated unconditionally; on a hart configuration without the
 * prerequisite extension they decode as ILLEGAL (see riscv_zcb.hpp).
 ******************************************************************************/

#ifndef RISCV_ZCB_OPGEN_HPP
#define RISCV_ZCB_OPGEN_HPP

#include <cstdint>
#include <random>
#include <vector>

namespace riscv {
namespace zcb {
namespace opgen {

// ============================================================================
// Random Number Generator
// ============================================================================

class RNG {
    std::mt19937 gen;
    
public:
    explicit RNG(uint32_t seed = std::random_device{}()) : gen(seed) {}
    
    void seed(uint32_t s) { gen.seed(s); }
    
    // Compressed register (x8-x15, encoded as 0-7)
    uint32_t creg() {
        return std::uniform_int_distribution<uint32_t>(0, 7)(gen);
    }
    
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

// C.LBU: 100 | 000 | rs1' | uimm[0] | uimm[1] | rd' | 00
inline uint16_t gen_c_lbu(RNG& rng) {
    uint32_t uimm = rng.range(0, 3);
    uint16_t instr = 0b00;
    instr |= (rng.creg() & 0x7) << 2;            // rd'
    instr |= (uimm & 0x1) << 6;                  // uimm[0]
    instr |= ((uimm >> 1) & 0x1) << 5;           // uimm[1]
    instr |= (rng.creg() & 0x7) << 7;            // rs1'
    instr |= 0b000 << 10;
    instr |= 0b100 << 13;
    return instr;
}

// C.LHU: 100 | 001 | rs1' | uimm[1] | 0 | rd' | 00
inline uint16_t gen_c_lhu(RNG& rng) {
    uint32_t uimm = rng.range(0, 1) * 2;         // uimm in {0, 2}
    uint16_t instr = 0b00;
    instr |= (rng.creg() & 0x7) << 2;
    instr |= ((uimm >> 1) & 0x1) << 5;
    instr |= (rng.creg() & 0x7) << 7;
    instr |= 0b001 << 10;
    instr |= 0b100 << 13;
    return instr;
}

// C.LH: 100 | 001 | rs1' | uimm[1] | 1 | rd' | 00
inline uint16_t gen_c_lh(RNG& rng) {
    return gen_c_lhu(rng) | (1u << 6);
}

// C.SB: 100 | 010 | rs1' | uimm[0] | uimm[1] | rs2' | 00
inline uint16_t gen_c_sb(RNG& rng) {
    uint32_t uimm = rng.range(0, 3);
    uint16_t instr = 0b00;
    instr |= (rng.creg() & 0x7) << 2;            // rs2'
    instr |= (uimm & 0x1) << 6;
    instr |= ((uimm >> 1) & 0x1) << 5;
    instr |= (rng.creg() & 0x7) << 7;
    instr |= 0b010 << 10;
    instr |= 0b100 << 13;
    return instr;
}

// C.SH: 100 | 011 | rs1' | uimm[1] | 0 | rs2' | 00
inline uint16_t gen_c_sh(RNG& rng) {
    uint32_t uimm = rng.range(0, 1) * 2;
    uint16_t instr = 0b00;
    instr |= (rng.creg() & 0x7) << 2;
    instr |= ((uimm >> 1) & 0x1) << 5;
    instr |= (rng.creg() & 0x7) << 7;
    instr |= 0b011 << 10;
    instr |= 0b100 << 13;
    return instr;
}

// Unary group: 100 | 111 | rsd' | 11 | op | 01
inline uint16_t gen_c_unary(RNG& rng, uint32_t op) {
    uint16_t instr = 0b01;
    instr |= (op & 0x7) << 2;
    instr |= 0b11 << 5;
    instr |= (rng.creg() & 0x7) << 7;
    instr |= 0b111 << 10;
    instr |= 0b100 << 13;
    return instr;
}

inline uint16_t gen_c_zext_b(RNG& rng) { return gen_c_unary(rng, 0b000); }
inline uint16_t gen_c_sext_b(RNG& rng) { return gen_c_unary(rng, 0b001); }
inline uint16_t gen_c_zext_h(RNG& rng) { return gen_c_unary(rng, 0b010); }
inline uint16_t gen_c_sext_h(RNG& rng) { return gen_c_unary(rng, 0b011); }
inline uint16_t gen_c_not(RNG& rng)    { return gen_c_unary(rng, 0b101); }

// C.MUL: 100 | 111 | rsd' | 10 | rs2' | 01
inline uint16_t gen_c_mul(RNG& rng) {
    uint16_t instr = 0b01;
    instr |= (rng.creg() & 0x7) << 2;            // rs2'
    instr |= 0b10 << 5;
    instr |= (rng.creg() & 0x7) << 7;            // rsd'
    instr |= 0b111 << 10;
    instr |= 0b100 << 13;
    return instr;
}

// ============================================================================
// Instruction Type Enum
// ============================================================================

enum class InstrType {
    C_LBU,
    C_LHU,
    C_LH,
    C_SB,
    C_SH,
    C_ZEXT_B,
    C_SEXT_B,
    C_ZEXT_H,
    C_SEXT_H,
    C_NOT,
    C_MUL,
    COUNT
};

// Bit for a type in the enable mask
constexpr uint64_t type_bit(InstrType t) { return 1ull << static_cast<unsigned>(t); }

// Named instruction-group masks
namespace groups {
    constexpr uint64_t MEM  = type_bit(InstrType::C_LBU) | type_bit(InstrType::C_LHU) |
                              type_bit(InstrType::C_LH)  | type_bit(InstrType::C_SB)  |
                              type_bit(InstrType::C_SH);
    constexpr uint64_t ALU  = type_bit(InstrType::C_ZEXT_B) | type_bit(InstrType::C_SEXT_B) |
                              type_bit(InstrType::C_ZEXT_H) | type_bit(InstrType::C_SEXT_H) |
                              type_bit(InstrType::C_NOT)    | type_bit(InstrType::C_MUL);
    constexpr uint64_t ALL  = ~0ull;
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
        gen_c_lbu, gen_c_lhu, gen_c_lh, gen_c_sb, gen_c_sh,
        gen_c_zext_b, gen_c_sext_b, gen_c_zext_h, gen_c_sext_h,
        gen_c_not, gen_c_mul
    };
    
    static constexpr size_t NUM_INSTR_TYPES = static_cast<size_t>(InstrType::COUNT);
    static constexpr uint64_t VALID_MASK = (1ull << NUM_INSTR_TYPES) - 1;

    template<size_t N>
    InstrType pick_enabled(const InstrType (&list)[N]) {
        for (int tries = 0; tries < 8; tries++) {
            InstrType t = list[rng.range(0, N - 1)];
            if (is_enabled(t)) return t;
        }
        for (InstrType t : list) if (is_enabled(t)) return t;
        return InstrType::COUNT;
    }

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
    
    // Generate a random Zcb instruction, uniformly over the ENABLED types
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
    
    // Generate a random memory (load/store) instruction
    uint16_t generate_memory() {
        static const InstrType mem_types[] = {
            InstrType::C_LBU, InstrType::C_LHU, InstrType::C_LH,
            InstrType::C_SB, InstrType::C_SH
        };
        InstrType t = pick_enabled(mem_types);
        return (t == InstrType::COUNT) ? generate_random() : generate(t);
    }
    
    // Generate a random ALU (register-only) instruction
    uint16_t generate_alu() {
        static const InstrType alu_types[] = {
            InstrType::C_ZEXT_B, InstrType::C_SEXT_B, InstrType::C_ZEXT_H,
            InstrType::C_SEXT_H, InstrType::C_NOT, InstrType::C_MUL
        };
        InstrType t = pick_enabled(alu_types);
        return (t == InstrType::COUNT) ? generate_random() : generate(t);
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
            "C.LBU", "C.LHU", "C.LH", "C.SB", "C.SH",
            "C.ZEXT.B", "C.SEXT.B", "C.ZEXT.H", "C.SEXT.H",
            "C.NOT", "C.MUL"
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
} // namespace zcb
} // namespace riscv

#endif // RISCV_ZCB_OPGEN_HPP
