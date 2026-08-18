#include "inline_hook.h"

#include <sys/mman.h>
#include <unistd.h>
#include <android/log.h>
#include <cstdint>
#include <cstring>

#define LOG_TAG "gm_mod"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace ihook {

namespace {

constexpr size_t kHookLen = 16;  // 4 条 arm64 指令（每条 4 字节）

// 检测 PC 相对寻址指令：adrp / adr / ldr(literal)
bool isPcRelative(uint32_t ins) {
    if ((ins & 0x9F000000u) == 0x90000000u) return true;  // adrp
    if ((ins & 0x1F000000u) == 0x10000000u) return true;  // adr
    if ((ins & 0x3B000000u) == 0x18000000u) return true;  // ldr (literal)
    return false;
}

// 在 dst 处写入 16 字节跳转：ldr x17, [pc, #8]; br x17; .quad target
void writeJump(void* dst, void* target) {
    uint32_t* p = static_cast<uint32_t*>(dst);
    p[0] = 0x58000051u;  // ldr x17, [pc, #8]
    p[1] = 0xD61F0220u;  // br x17
    uintptr_t addr = reinterpret_cast<uintptr_t>(target);
    memcpy(p + 2, &addr, sizeof(addr));
}

}  // namespace

bool hook(void* target, void* replacement, void** trampoline_out) {
    if (!target || !replacement) return false;

    const uint32_t* code = static_cast<const uint32_t*>(target);
    for (size_t i = 0; i < kHookLen / 4; i++) {
        if (isPcRelative(code[i])) {
            LOGE("inline hook rejected: pc-relative insn at +%zu", i * 4);
            return false;
        }
    }

    // 分配 trampoline（原指令 + 跳回原函数剩余部分）
    const long page_size = sysconf(_SC_PAGESIZE);
    void* tramp = mmap(nullptr, static_cast<size_t>(page_size),
                       PROT_READ | PROT_WRITE | PROT_EXEC,
                       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (tramp == MAP_FAILED) {
        LOGE("inline hook mmap failed");
        return false;
    }

    memcpy(tramp, target, kHookLen);
    writeJump(static_cast<char*>(tramp) + kHookLen,
              static_cast<char*>(target) + kHookLen);

    // 目标页改为可写
    const uintptr_t page_start =
        reinterpret_cast<uintptr_t>(target) & ~(static_cast<uintptr_t>(page_size) - 1);
    if (mprotect(reinterpret_cast<void*>(page_start), static_cast<size_t>(page_size),
                 PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
        LOGE("inline hook mprotect failed");
        munmap(tramp, static_cast<size_t>(page_size));
        return false;
    }

    // 改写目标入口
    writeJump(target, replacement);

    // 刷新指令缓存
    __builtin___clear_cache(static_cast<char*>(target), static_cast<char*>(target) + kHookLen + 16);
    __builtin___clear_cache(static_cast<char*>(tramp), static_cast<char*>(tramp) + kHookLen + 16);

    if (trampoline_out) *trampoline_out = tramp;
    return true;
}

}  // namespace ihook
