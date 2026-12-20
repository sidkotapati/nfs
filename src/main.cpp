#include "src/tcp_server.h"

#include <iostream>
#include <unistd.h>

int main() {
  nfs::TCPServer server(20490);

  std::cout << "Listening on port 20490\n";

  while (true) {
    int client_fd = server.accept_client();

    if (client_fd == -1) {
      perror("accept");
      continue;
    }

    std::cout << "Client connected\n";

    // Handle client requests here

    ::close(client_fd);
  }
}
