#pragma once

#include <array>
#include <cstdint>
#include <optional>

namespace nfs {
std::optional<std::array<char, 4>> encode_xid(std::uint32_t xid);
}
