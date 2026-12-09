#include <cstddef>
#include <cstdint>

extern char _end;
extern char _heap_limit;

extern "C" {
void* __dso_handle = nullptr;
volatile std::uintptr_t xpert_heap_high_water = 0;
void _init() {}
void _fini() {}
}

extern "C" [[noreturn]] void arm_exit(std::uint32_t code) {
    if (*reinterpret_cast<volatile std::uint32_t*>(&_heap_limit) != 0x51accafeU) {
        code = 243;
    }
    std::uint32_t block[2] = {0x20026U, code};
    register std::uint32_t r0 __asm__("r0") = 0x20U;
    register std::uint32_t* r1 __asm__("r1") = block;
    __asm__ volatile("bkpt 0xAB" : : "r"(r0), "r"(r1) : "memory");
    for (;;) {
    }
}

extern "C" void* _sbrk(std::ptrdiff_t increment) {
    static auto current = reinterpret_cast<std::uintptr_t>(&_end);
    const auto base = reinterpret_cast<std::uintptr_t>(&_end);
    const auto limit = reinterpret_cast<std::uintptr_t>(&_heap_limit);
    const auto previous = current;
    if (increment < 0) {
        const auto decrease = static_cast<std::uintptr_t>(-(increment + 1)) + 1U;
        if (current < base || decrease > current - base) {
            arm_exit(242);
        }
        current -= decrease;
        return reinterpret_cast<void*>(previous);
    }
    if (current > limit || static_cast<std::uintptr_t>(increment) > limit - current) {
        arm_exit(240);
    }
    current += static_cast<std::uintptr_t>(increment);
    if (current - base > xpert_heap_high_water) {
        xpert_heap_high_water = current - base;
    }
    return reinterpret_cast<void*>(previous);
}

extern "C" [[noreturn]] void _exit(int status) { arm_exit(status == 0 ? 241U : static_cast<std::uint32_t>(status)); }
