# NFS

C++23 starter using Bazel 9.2.0 via Bazelisk. Run from the repository root.

```sh
bazel build //:nfs
bazel test //...
bazel run //:nfs
```

## NFSv3 and MOUNTv3 bindings

Edit protocol/nfs.x and protocol/mount.x, derived from
[RFC 1813](https://www.rfc-editor.org/rfc/rfc1813). The definitions use XDR
int for 32-bit integers and normalize FSINFO3args and MNT3_OK references.

Run `bazel build //protocol` to generate and compile both sets of XDR codecs.
The build uses rpcgen from PATH (Apple developer tools on macOS, rpcsvc-proto
on Debian/Ubuntu). macOS uses system RPC. Linux expects libtirpc-dev.

Depend on `//protocol` and include `"protocol/nfs.h"` or `"protocol/mount.h"`.
Generated files live under bazel-bin/protocol. The library provides data
types, procedure declarations and serialization. Service handlers and RPC
dispatch remain to be implemented.

Run `bazel test //:protocol_test` to check READ and MNT wire encodings.
