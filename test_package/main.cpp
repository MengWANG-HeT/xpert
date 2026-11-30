#include <cstdio>

#include "xpert/api/xpert_api.h"

int main() {
    std::printf("xpert version=%s abi=%u\n", xpert_version_string(), xpert_abi_version());
    return 0;
}
