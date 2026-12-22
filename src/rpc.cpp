#include "src/rpc.h"

#include <arpa/inet.h>
#include <boost/scope/scope_exit.hpp>
#include <cassert>
#include <rpc/rpc.h>
#include <rpc/rpc_msg.h>
#include <rpc/xdr.h>
#include <span>
#include <stdexcept>
#include <sys/socket.h>
#include <vector>

namespace nfs {

constexpr std::uint32_t LAST_FRAGMENT_BIT_MASK{1u << 31};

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

static void read_exact(const int fd, std::span<std::byte> buf) {
  if (buf.empty()) {
    return;
  }

  const ssize_t expected_bytes_recv{static_cast<ssize_t>(buf.size())};
  if (::recv(fd, buf.data(), buf.size(), MSG_WAITALL) != expected_bytes_recv) {
    throw std::runtime_error("recv in read_exact failed");
  }
}

static void write_exact(const int fd, std::span<const std::byte> buf) {
  if (buf.empty())
    return;

  ssize_t total_bytes_sent{0};
  while (total_bytes_sent < buf.size()) {
    const ssize_t bytes_to_send{static_cast<ssize_t>(buf.size()) -
                                total_bytes_sent};
    const ssize_t bytes_sent{
        ::send(fd, buf.data() + total_bytes_sent, bytes_to_send, 0)};

    if (bytes_sent <= 0)
      throw std::runtime_error("send in write_exact failed");

    total_bytes_sent += bytes_sent;
  }
}

// Assemble one RPC record (RFC 5531 section 11).
[[nodiscard]] std::vector<std::byte> read_rpc_record(const int fd) {
  bool should_continue_receiving_data{true};
  std::vector<std::byte> msg_data;
  do {
    // read 4 bytes for the header
    std::uint32_t fragment_size{0};
    read_exact(fd, std::as_writable_bytes(std::span{&fragment_size, 1}));
    fragment_size = ntohl(fragment_size);

    should_continue_receiving_data =
        ((fragment_size & LAST_FRAGMENT_BIT_MASK) == 0);
    fragment_size &= ~LAST_FRAGMENT_BIT_MASK;

    std::size_t msg_data_offset{msg_data.size()};
    msg_data.resize(msg_data_offset + fragment_size);
    read_exact(fd, std::span{msg_data}.subspan(msg_data_offset));
  } while (should_continue_receiving_data);

  return msg_data;
}

/// BRIEF:
void send_rpc_response(const int fd, rpc_msg rpc_response) {
  std::vector<std::byte> buffer(4096);
  XDR xdr_rpc_response_wrapper;
  std::span header = std::span{buffer}.first(sizeof(std::uint32_t));
  std::span payload = std::span{buffer}.subspan(sizeof(std::uint32_t));
  xdrmem_create(&xdr_rpc_response_wrapper,
                reinterpret_cast<char *>(payload.data()), payload.size(),
                XDR_ENCODE);
  auto scope_guard = boost::scope::scope_exit(
      [&]() { xdr_destroy(&xdr_rpc_response_wrapper); });

  const int success{xdr_replymsg(&xdr_rpc_response_wrapper, &rpc_response)};
  if (success == 0)
    throw std::runtime_error("encoding error in send_rpc_response");

  const unsigned int encoded_size{xdr_getpos(&xdr_rpc_response_wrapper)};

  // prepend byte stream with encoded size and last fragment sentinel
  const std::uint32_t marker = htonl(encoded_size | LAST_FRAGMENT_BIT_MASK);
  std::memcpy(header.data(), &marker, sizeof(marker));

  // now send it over the wire.
  write_exact(fd, std::span{buffer}.first(encoded_size + sizeof(unsigned int)));
}

} // namespace nfs
