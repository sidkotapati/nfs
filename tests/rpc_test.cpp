#include "src/rpc.h"

#include <catch2/catch_test_macros.hpp>

#include <arpa/inet.h>
#include <rpc/rpc.h>
#include <sys/socket.h>
#include <unistd.h>

#include <stdexcept>
#include <string_view>

TEST_CASE("XID is encoded in network byte order") {
    constexpr std::array<char, 4> expected{1, 2, 3, 4};
    REQUIRE(nfs::encode_xid(0x01020304) == expected);
}

namespace {
using namespace std::string_view_literals;

struct Socket {
    int fd;
    explicit Socket(int value) : fd(value) {}
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;
    ~Socket() { if (fd >= 0) ::close(fd); }
};

// All fixtures fit in a single small socket write. Half-close so a reader
// that consumes too much fails immediately instead of waiting for more.
void send_input(int fd, std::string_view wire) {
    REQUIRE(::send(fd, wire.data(), wire.size(), 0) == static_cast<ssize_t>(wire.size()));
    REQUIRE(::shutdown(fd, SHUT_WR) == 0);
}

TEST_CASE("RPC record framing on a connected byte stream", "[record]") {
    int pair[2];
    REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0);
    Socket writer(pair[0]), reader(pair[1]);

    SECTION("a final fragment includes its payload") {
        send_input(writer.fd, "\x80\0\0\x02" "ab"sv);
        const std::vector expected{std::byte{'a'}, std::byte{'b'}};
        REQUIRE(nfs::read_rpc_record(reader.fd) == expected);
    }

    SECTION("empty fragments are valid") {
        send_input(writer.fd, "\0\0\0\0" "\x80\0\0\0"sv);
        REQUIRE(nfs::read_rpc_record(reader.fd).empty());
    }

    SECTION("a truncated marker fails") {
        send_input(writer.fd, "\x80\0"sv);
        REQUIRE_THROWS_AS(nfs::read_rpc_record(reader.fd), std::runtime_error);
    }

    SECTION("a truncated payload fails") {
        send_input(writer.fd, "\x80\0\0\x03" "ab"sv);
        REQUIRE_THROWS_AS(nfs::read_rpc_record(reader.fd), std::runtime_error);
    }

    SECTION("missing final fragment fails") {
        send_input(writer.fd, "\0\0\0\x01" "a"sv);
        REQUIRE_THROWS_AS(nfs::read_rpc_record(reader.fd), std::runtime_error);
    }
}

TEST_CASE("TCP loopback preserves the next record after reassembly", "[loopback]") {
    Socket listener(::socket(AF_INET, SOCK_STREAM, 0));
    REQUIRE(listener.fd >= 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    auto* addr = reinterpret_cast<sockaddr*>(&address);
    socklen_t size = sizeof(address);
    REQUIRE(::bind(listener.fd, addr, size) == 0);
    REQUIRE(::getsockname(listener.fd, addr, &size) == 0);
    REQUIRE(::listen(listener.fd, 1) == 0);

    Socket client(::socket(AF_INET, SOCK_STREAM, 0));
    REQUIRE(client.fd >= 0);
    REQUIRE(::connect(client.fd, addr, size) == 0);
    Socket server(::accept(listener.fd, nullptr, nullptr));
    REQUIRE(server.fd >= 0);

    send_input(client.fd, "\0\0\0\x02" "a\0"
                          "\x80\0\0\x01" "b"
                          "\x80\0\0\x01" "c"sv);
    const std::vector first{std::byte{'a'}, std::byte{0}, std::byte{'b'}};
    const std::vector second{std::byte{'c'}};
    REQUIRE(nfs::read_rpc_record(server.fd) == first);
    REQUIRE(nfs::read_rpc_record(server.fd) == second);
}

TEST_CASE("NFSv3 NULL call returns a framed RPC success with the same XID", "[roundtrip]") {
    int pair[2];
    REQUIRE(::socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0);
    Socket client(pair[0]), server(pair[1]);

    // Independent XDR fixture: 40-byte CALL, RPC v2, NFSv3, NULL, AUTH_NONE.
    send_input(client.fd, "\x80\0\0\x28"
                          "\x01\x02\x03\x04" "\0\0\0\0" "\0\0\0\x02"
                          "\0\x01\x86\xa3" "\0\0\0\x03" "\0\0\0\0"
                          "\0\0\0\0\0\0\0\0" "\0\0\0\0\0\0\0\0"sv);

    auto record = nfs::read_rpc_record(server.fd);
    REQUIRE(record.size() == 40);
    XDR stream{};
    rpc_msg request{};
    xdrmem_create(&stream, reinterpret_cast<char*>(record.data()), record.size(), XDR_DECODE);
    const bool decoded = xdr_callmsg(&stream, &request);
    xdr_destroy(&stream);
    REQUIRE(decoded);
    REQUIRE(request.rm_call.cb_proc == 0);

    rpc_msg reply{};
    reply.rm_xid = request.rm_xid;
    reply.rm_direction = REPLY;
    reply.rm_reply.rp_stat = MSG_ACCEPTED;
    auto& accepted = reply.rm_reply.rp_acpt;
    accepted.ar_verf.oa_flavor = AUTH_NONE;
    accepted.ar_stat = SUCCESS;
    accepted.ar_results.proc = reinterpret_cast<xdrproc_t>(xdr_void);
    nfs::send_rpc_response(server.fd, reply);
    REQUIRE(::shutdown(server.fd, SHUT_WR) == 0);

    // Check the wire directly, without trusting the received length for allocation.
    std::uint32_t marker{};
    REQUIRE(::recv(client.fd, &marker, sizeof(marker), MSG_WAITALL) == 4);
    REQUIRE(ntohl(marker) == (0x80000000u | 24u));
    std::array<std::uint32_t, 6> payload{};
    REQUIRE(::recv(client.fd, payload.data(), sizeof(payload), MSG_WAITALL) == 24);
    const std::array<std::uint32_t, 6> expected{
        htonl(0x01020304), htonl(REPLY), htonl(MSG_ACCEPTED), htonl(AUTH_NONE), 0, htonl(SUCCESS)};
    REQUIRE(payload == expected);
    char extra;
    REQUIRE(::recv(client.fd, &extra, 1, 0) == 0);
}
} // namespace
