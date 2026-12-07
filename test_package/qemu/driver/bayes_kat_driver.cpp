// 贝叶斯引擎 KAT 裸机 driver（轨道 B：SoC 用户态，qemu-aarch64）。
//
// 判定逻辑在 bayes_kat_check.hpp（与宿主单测、Renode 共用同一个 bayes_kat_run()）；
// 本文件只提供 QEMU 用户态的 model.bin 来源（argv[1] 读文件）与进程退出码协议。

#include <cstdio>
#include <string>

#include "bayes_kat_check.hpp"

static bool read_file(const char* path, std::string* out) {
    std::FILE* f = std::fopen(path, "rb");
    if (f == nullptr) {
        return false;
    }
    char buf[4096];
    std::size_t n = 0;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) {
        out->append(buf, n);
    }
    std::fclose(f);
    return true;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        return 198; // 缺 model.bin 路径
    }
    std::string bytes;
    if (!read_file(argv[1], &bytes)) {
        return 197; // model.bin 不可读
    }
    const int rc = bayes_kat_run(bytes);
    if (rc != BAYES_KAT_PASS) {
        std::printf("[bayes_kat] FAIL rc=%d case=%s attr=%d %s\n", rc,
                    bayes_kat_fail_label != nullptr ? bayes_kat_fail_label : "?",
                    bayes_kat_fail_attr, bayes_kat_fail_detail.c_str());
    }
    return rc;
}
