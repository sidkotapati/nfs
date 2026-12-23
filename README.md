# NFS

An NFSv3 file server written in C++26 and built with Bazel, designed to run on Linux in my home lab.

## Protocols

- [RFC 1813](https://www.rfc-editor.org/rfc/rfc1813) — NFSv3 and MOUNTv3
- [RFC 5531](https://www.rfc-editor.org/rfc/rfc5531) — ONC RPC v2
- [RFC 4506](https://www.rfc-editor.org/rfc/rfc4506) — XDR serialization

## Dependencies

- A C++26 compiler and Bazel 9.2.0 via Bazelisk
- `rpcgen` and `libtirpc` on Linux (`rpcsvc-proto` and `libtirpc-dev` on Debian/Ubuntu)
- Bazel fetches Boost.Scope and Boost.Thread for the server and Catch2 for tests

## Build

```sh
bazel build //:nfs
bazel test //...
bazel run //:nfs
```
