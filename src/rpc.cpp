#include "src/rpc.h"

#include <rpc/rpc.h>
#include <span>
#include <sys/socket.h>

namespace nfs {
std::optional<std::array<char, 4>> encode_xid(std::uint32_t xid) {
  std::array<char, 4> bytes{};
  XDR stream{};
  xdrmem_create(&stream, bytes.data(), bytes.size(), XDR_ENCODE);
  unsigned int value = xid;
  const bool ok = xdr_u_int(&stream, &value);
  xdr_destroy(&stream);
  if (!ok) {
    return std::nullopt;
  }
  return bytes;
}

bool read_exact(const int fd, std::span<std::byte> buf) {
    return recv(fd, buf.data(), buf.size(), MSG_WAITALL) != buf.size();
}


/// BRIEF: decode a rpc message
std::vector<std::byte> read_rpc_record(const int fd) {
    constexpr std::uint32_t LAST_FRAGMENT_BIT_MASK{ 1u << 31 };

    bool should_continue_receiving_data{ true };
    std::vector<std::byte> msg_data;
    do {
        // read 4 bytes for the header
        std::uint32_t fragment_size{ 0 };
        if (recv(fd, &fragment_size, sizeof(std::uint32_t), MSG_WAITALL)) {
            throw std::runtime_error("failed to read rpc header");
        };


        fragment_size = ntohl(fragment_size);
        should_continue_receiving_data = ((fragment_size & LAST_FRAGMENT_BIT_MASK) == 0);
        fragment_size &= ~LAST_FRAGMENT_BIT_MASK;


        std::size_t msg_data_offset{ msg_data.size() };
        msg_data.resize( msg_data_offset + fragment_size );
        if (read_exact(fd, msg_data.data() + msg_data_offset, fragment_size, MSG_WAITALL) != fragment_size) { 
            throw std::runtime_error("failed to read rpc data");
        }
    } while (should_continue_receiving_data);

    return msg_data;
}

} // namespace nfs
