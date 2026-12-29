# Developing guide:
## Tools:
[ruri](https://github.com/RuriOSS/ruri):Lightweight, User-friendly Linux-container Implementation         
ruri is published with the MIT License.      
You can use these tools to make your own container manager, it will be very easy.      
## Why ruri:
ruri is a lightweight and simple container backend.      
ruri is easy to use, you just need to `unset LD_PRELOAD` and run it.      
ruri is more secure than chroot/unshare command.      
ruri is more powerful than chroot/unshare command.       
## C++ implementation:
Daijin's shell orchestration is implemented in C++.
The binary is built from `src/` with Bazel. Headers are colocated with their implementations and the source tree is organized by responsibility: `cli/` (argument parsing and commands), `container/` (container lifecycle and setup), `config/` (paths and persisted configuration), `image/` (rootfs pulling, registry access, downloads and mirrors), `backend/` (proot runtime and procfs fixtures), and `system/` (OS and utility helpers).
```
bazel build //:daijin --compilation_mode=opt
bazel build //:daijin-deb --compilation_mode=opt
bazel run //:format
```
The second target produces the Termux package at `bazel-bin/daijin.deb`.
The `format` target formats C++ and shell sources and requires `clang-format` and `shfmt`.
Third-party libraries (zlib, zstd, xz/lzma and libarchive) are resolved from the Bazel Central Registry (BCR).
`share/fixup.sh` remains a shell script because it runs inside the container; it is embedded into the binary at build time and executed during container setup.
The old `proot_start.sh` is replaced by `daijin proot`. All operations are explicit non-interactive commands (see the usage section in `README.md` or run `daijin help`); there is no interactive menu.
The command-line interface is implemented in `src/main.cpp` without an external parser.
[.github/workflows/release.yml](.github/workflows/release.yml) cross-compiles daijin with Bazel and the Android NDK from those sources, then assembles `aarch64` and `x86_64` `.deb` packages when a release is published (or when manually dispatched) and uploads them to the release. For local Termux builds use `bazel build //:daijin --compilation_mode=opt`.
## How to create a container manually:
### You should install daijin first.
Or you can just modify the source for your project.          
### Get a rootfs tarball:
Download an LXC/Docker rootfs and use it as `rootfs.tar.xz` in the examples below.
### Unpack the rootfs to ./test
For ruri:      
```
sudo mkdir test
sudo tar -xvf rootfs.tar.xz -C ./test
```
For proot:       
```
mkdir test
proot --link2symlink -0 tar -xvf rootfs.tar.xz -C ./test
```
### Run the fixup script in container
For ruri:      
```
cp /data/data/com.termux/files/usr/share/daijin/fixup.sh ./test/tmp/
unset LD_PRELOAD
ruri ./test /tmp/fixup.sh
```
For proot:      
You should use `daijin proot` (the replacement for proot_start.sh).
```
# daijin proot will automatically mount $PREFIX/tmp to /tmp
cp /data/data/com.termux/files/usr/share/daijin/fixup.sh /data/data/com.termux/files/usr/tmp
daijin proot -r ./test /tmp/fixup.sh
```
### Start the container:
For ruri:      
```
unset LD_PRELOAD
ruri ./test
```
For proot:      
You should use `daijin proot`.
```
daijin proot -r ./test
```
Very Simple, as you can see.      

<p align="center">「Shine as you can be」</p>
