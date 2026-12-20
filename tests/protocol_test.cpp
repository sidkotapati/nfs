#include "protocol/mount.h"
#include "protocol/nfs.h"

#include <array>

static_assert(NFS_PROGRAM == 100003 && NFS_V3 == 3 && NFSPROC3_READ == 6);
static_assert(MOUNT_PROGRAM == 100005 && MOUNT_V3 == 3 && MOUNTPROC3_MNT == 1);

template <size_t N, class T>
bool matches_wire(T& value, bool_t (*encode)(XDR*, T*),
                  const std::array<char, N>& expected) {
    std::array<char, N> bytes{};
    XDR stream{};
    xdrmem_create(&stream, bytes.data(), N, XDR_ENCODE);
    const bool ok = encode(&stream, &value) && xdr_getpos(&stream) == N;
    xdr_destroy(&stream);
    return ok && bytes == expected;
}

int main() {
    char handle[] = {'a', 'b'};
    READ3args read{};
    read.file.data = {2, handle};
    read.offset = 0x0102030405060708ULL;
    read.count = 4096;
    constexpr std::array<char, 20> request{
        0, 0, 0, 2, 'a', 'b', 0, 0,
        1, 2, 3, 4, 5, 6, 7, 8, 0, 0, 16, 0};
    if (!matches_wire(read, xdr_READ3args, request)) return 1;

    mountres3 mount{};
    mount.fhs_status = MNT3_OK;
    auto& info = mount.mountres3_u.mountinfo;
    info.fhandle = {2, handle};
    int flavor = AUTH_UNIX;
    info.auth_flavors = {1, &flavor};
    constexpr std::array<char, 20> reply{
        0, 0, 0, 0, 0, 0, 0, 2, 'a', 'b', 0, 0,
        0, 0, 0, 1, 0, 0, 0, 1};
    return matches_wire(mount, xdr_mountres3, reply) ? 0 : 2;
}
