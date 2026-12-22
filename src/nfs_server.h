#pragma once

#include "src/tcp_server.h"

namespace nfs {

class NFSServer {
private:
  TCPServer tcp_server_;

public:
  void run();
};

} // namespace nfs
