#pragma once

#include <cstdint>

// TCP server interface will go here.

namespace nfs {

class TCPServer {
public:
  explicit TCPServer(std::uint16_t port);
  ~TCPServer();

  TCPServer(const TCPServer &) = delete;
  TCPServer &operator=(const TCPServer &) = delete;
  TCPServer(TCPServer &&) = delete;
  TCPServer &operator=(TCPServer &&) = delete;

  int accept_client();

private:
  int server_fd_{-1};
};

} // namespace nfs
