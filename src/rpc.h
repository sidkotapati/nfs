#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>
#include <optional>

struct rpc_msg;

namespace nfs {
std::vector<std::byte> read_rpc_record(int fd);
void send_rpc_response(int fd, rpc_msg rpc_response);
std::optional<std::array<char, 4>> encode_xid(std::uint32_t xid);
}
