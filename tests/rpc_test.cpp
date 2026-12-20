#include "src/rpc.h"

int main() {
    constexpr std::array<char, 4> expected{1, 2, 3, 4};
    return nfs::encode_xid(0x01020304) == expected ? 0 : 1;
}
