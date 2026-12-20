#include "src/tcp_server.h"

#include <algorithm>
#include <cstdint>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

namespace nfs {

TCPServer::TCPServer(std::uint16_t port) {
  server_fd_ = socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd_ == -1)
    throw std::runtime_error("socket failed to initialize");

  int opt{1};
  setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

  sockaddr_in server_addr{.sin_family = AF_INET,
                          .sin_port = htons(port),
                          .sin_addr = {.s_addr = htonl(INADDR_ANY)}};

  if (bind(server_fd_, reinterpret_cast<sockaddr *>(&server_addr),
           sizeof(server_addr)) != 0) {
    close(server_fd_);
    throw std::runtime_error("bind call failed");
  }

  if (listen(server_fd_, SOMAXCONN) != 0) {
    close(server_fd_);
    throw std::runtime_error("listen call failed");
  }
}

TCPServer::~TCPServer() {
  if (server_fd_ != -1)
    ::close(server_fd_);
}

int TCPServer::accept_client() {
  return ::accept(server_fd_, nullptr, nullptr);
}

} // namespace nfs
