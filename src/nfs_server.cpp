#include "src/nfs_server.h"
#include "src/rpc.h"
#include "src/tcp_server.h"

#include <boost/scope/scope_exit.hpp>
#include <boost/thread.hpp>
#include <cassert>
#include <memory>
#include <rpc/rpc_msg.h>
#include <vector>

namespace nfs {

NFSServer::NFSServer(std::uint16_t port) : tcp_server_(port) {}

NFSServer::connection_handler(const int client_fd) {
  auto socket_guard =
      boost::scope::scope_exit([client_fd]() { close(client_fd); });

  while (connection_alive) {
    std::vector<std::byte> rpc_data{read_rpc_record(client_fd)};

    XDR xdr_rpc_data_wrapper;
    xdrmem_create(&xdr_rpc_data_wrapper, static_cast<char *>(rpc_data.data()),
                  0, XDR_DECODE);

    rpc_msg rpc_header;
    xdr_callmsg(&xdr_obj, &rpc_header);

    assert(rpc_header.rm_direction == CALL);
    switch (rpc_header.ru.cb_proc) {
    case NFSPROC3_NULL:
      // there's no arguments to decode

      // let's send a resopnse back now
      rpc_msg rpc_response{};

      rpc_response.rm_xid = rpc_header.rm_xid;
      rpc_response.rm_direction = REPLY;
      rpc_response.rm_reply.rp_stat = MSG_ACCEPTED;

      auto& accepted = rpc_response.rm_reply.rp_acpt;

      accepted.ar_verf = {
        .oa_flavor = AUTH_NONE,
        .oa_base = nullptr,
        .oa_length = 0
      };

      accepted.ar_stat = SUCCESS;
      accepted.ar_results.where = nullptr;
      accepted.ar_results.proc = reinterpret_cast<xdrproc_t>(xdr_void);

      send_rpc_response(client_fd, rpc_response);

    default:
      assert(false);
    }
  }

NFSserver::run() {
  while (true) {
    const int client_fd{tpc_server_.accept_client()};

    boost::thread connection_thread{boost::thread(this, client_fd)};
    connection_thread.detach();
  }
}

} // namespace nfs
