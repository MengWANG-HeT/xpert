// RISC-V 64 裸机运行时：提供 -nostdlib 下缺失的最小 libc 子集。
// 规则/贝叶斯引擎链接所需（memset/memcpy/memmove + operator new/delete），无 malloc/printf。
// 裸机串行、无锁、无中断重入，逐字节实现即可。
//
// 堆：贝叶斯引擎是「有界堆」（load_model 一次性分配、推理路径不分配，plan D-09/A2），
// 用 bump 分配器即可：单调递增、delete 不回收。64 MiB 覆盖 model.bin 解析 + infer 临时
// + export/import 往返的峰值（dram 256 MiB 足够）。

#include <cstddef>
#include <cstdint>

namespace {

constexpr std::size_t kHeapSize = 64U * 1024U * 1024U;
alignas(16) unsigned char g_heap[kHeapSize];
std::size_t g_heap_used = 0;

void* heap_alloc(std::size_t n) {
    std::size_t aligned = (g_heap_used + 15U) & ~std::size_t{15U};
    if (aligned + n > kHeapSize) {
        for (;;) {
        } // 堆耗尽：裸机无异常，停机
    }
    g_heap_used = aligned + n;
    return g_heap + aligned;
}

} // namespace

void* operator new(std::size_t n) { return heap_alloc(n); }
void* operator new[](std::size_t n) { return heap_alloc(n); }
void operator delete(void*) noexcept {}
void operator delete[](void*) noexcept {}
void operator delete(void*, std::size_t) noexcept {}
void operator delete[](void*, std::size_t) noexcept {}

extern "C" void* memset(void* s, int c, unsigned long n) {
    unsigned char* p = static_cast<unsigned char*>(s);
    while (n > 0) {
        *p++ = static_cast<unsigned char>(c);
        --n;
    }
    return s;
}

extern "C" void* memcpy(void* dest, const void* src, unsigned long n) {
    unsigned char* d = static_cast<unsigned char*>(dest);
    const unsigned char* s = static_cast<const unsigned char*>(src);
    while (n > 0) {
        *d++ = *s++;
        --n;
    }
    return dest;
}

extern "C" void* memmove(void* dest, const void* src, unsigned long n) {
    unsigned char* d = static_cast<unsigned char*>(dest);
    const unsigned char* s = static_cast<const unsigned char*>(src);
    if (d < s) {
        while (n > 0) {
            *d++ = *s++;
            --n;
        }
    } else {
        d += n;
        s += n;
        while (n > 0) {
            *--d = *--s;
            --n;
        }
    }
    return dest;
}
