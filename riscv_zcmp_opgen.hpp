/*******************************************************************************
 * RISC-V Zcmp Random Opcode Generator
 *
 * Generates valid, random Zcmp (compressed prologue/epilogue) 16-bit
 * instructions with all fields randomized within legal bounds:
 *   - rlist is drawn from 4-15 (0-3 are reserved for future EABI variants)
 *   - spimm covers the full 0-3 range
 *   - CM.MVSA01 always has r1s' != r2s' (equal operands are reserved)
 ******************************************************************************/

#ifndef RISCV_ZCMP_OPGEN_HPP
#define RISCV_ZCMP_OPGEN_HPP

#include <cstdint>
#include <random>
#include <vector>

namespace riscv {
namespace zcmp {
namespace opgen {

// ============================================================================
// Random Number Generator
// ============================================================================

class RNG {
    std::mt19937 gen;
    
public:
    explicit RNG(uint32_t seed = std::random_device{}()) : gen(seed) {}
    
    void seed(uint32_t s) { gen.seed(s); }
    
    // Register list (4-15; 0-3 are reserved)
    uint32_t rlist() {
        return std::uniform_int_distribution<uint32_t>(4, 15)(gen);
    }
    
    // spimm (0-3)
    uint32_t spimm() {
        return std::uniform_int_distribution<uint32_t>(0, 3)(gen);
    }
    
    // sreg specifier (0-7)
    uint32_t sreg() {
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

// Push/pop family: 101 | slot | rlist | spimm | 10
inline uint16_t gen_cm_pushpop(RNG& rng, uint32_t slot) {
    uint16_t instr = 0b10;
    instr |= (rng.spimm() & 0x3) << 2;
    instr |= (rng.rlist() & 0xF) << 4;
    instr |= (slot & 0x1F) << 8;
    instr |= 0b101 << 13;
    return instr;
}

inline uint16_t gen_cm_push(RNG& rng)    { return gen_cm_pushpop(rng, 0b11000); }
inline uint16_t gen_cm_pop(RNG& rng)     { return gen_cm_pushpop(rng, 0b11010); }
inline uint16_t gen_cm_popretz(RNG& rng) { return gen_cm_pushpop(rng, 0b11100); }
inline uint16_t gen_cm_popret(RNG& rng)  { return gen_cm_pushpop(rng, 0b11110); }

// CM.MVSA01: 101 | 011 | r1s' | 01 | r2s' | 10   (r1s' != r2s')
inline uint16_t gen_cm_mvsa01(RNG& rng) {
    uint32_t r1s = rng.sreg();
    uint32_t r2s;
    do {
        r2s = rng.sreg();
    } while (r2s == r1s);
    uint16_t instr = 0b10;
    instr |= (r2s & 0x7) << 2;
    instr |= 0b01 << 5;
    instr |= (r1s & 0x7) << 7;
    instr |= 0b011 << 10;
    instr |= 0b101 << 13;
    return instr;
}

// CM.MVA01S: 101 | 011 | r1s' | 11 | r2s' | 10   (r1s' == r2s' is legal)
inline uint16_t gen_cm_mva01s(RNG& rng) {
    uint16_t instr = 0b10;
    instr |= (rng.sreg() & 0x7) << 2;
    instr |= 0b11 << 5;
    instr |= (rng.sreg() & 0x7) << 7;
    instr |= 0b011 << 10;
    instr |= 0b101 << 13;
    return instr;
}

// ============================================================================
// Instruction Type Enum
// ============================================================================

enum class InstrType {
    CM_PUSH,
    CM_POP,
    CM_POPRETZ,
    CM_POPRET,
    CM_MVSA01,
    CM_MVA01S,
    COUNT
};

// Bit for a type in the enable mask
constexpr uint64_t type_bit(InstrType t) { return 1ull << static_cast<unsigned>(t); }

// Named instruction-group masks
namespace groups {
    constexpr uint64_t PUSH_POP = type_bit(InstrType::CM_PUSH)    |
                                  type_bit(InstrType::CM_POP)     |
                                  type_bit(InstrType::CM_POPRETZ) |
                                  type_bit(InstrType::CM_POPRET);
    constexpr uint64_t MOVE     = type_bit(InstrType::CM_MVSA01) |
                                  type_bit(InstrType::CM_MVA01S);
    constexpr uint64_t ALL      = ~0ull;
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
        gen_cm_push, gen_cm_pop, gen_cm_popretz, gen_cm_popret,
        gen_cm_mvsa01, gen_cm_mva01s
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
    
    // Generate a random Zcmp instruction, uniformly over the ENABLED types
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
    
    // Generate a random push/pop-family instruction
    uint16_t generate_push_pop() {
        static const InstrType pp_types[] = {
            InstrType::CM_PUSH, InstrType::CM_POP,
            InstrType::CM_POPRETZ, InstrType::CM_POPRET
        };
        InstrType t = pick_enabled(pp_types);
        return (t == InstrType::COUNT) ? generate_random() : generate(t);
    }
    
    // Generate a random move-group instruction (no memory access, no
    // control flow)
    uint16_t generate_move() {
        static const InstrType mv_types[] = {
            InstrType::CM_MVSA01, InstrType::CM_MVA01S
        };
        InstrType t = pick_enabled(mv_types);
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
            "CM.PUSH", "CM.POP", "CM.POPRETZ", "CM.POPRET",
            "CM.MVSA01", "CM.MVA01S"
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
} // namespace zcmp
} // namespace riscv

#endif // RISCV_ZCMP_OPGEN_HPP
