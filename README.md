<p align="center">「Suzume, doesn't love me...」</p>

# Notice:
As we don't have maintainers for this project, this repo will be public archive.

And, if you have any project that uses our projects, or you want to make your own contribution, feel free to contact the RuriOSS maintainers

# Something might useful:
Currently, the only useful things here are:

[fixup.sh](share/fixup.sh) - a script to fixup the network issue in container (embedded into the C++ binary at build time).

`daijin proot` - run a proot container; replaces the old `proot_start.sh`.

# Command line usage:
Daijin uses explicit non-interactive commands; the interactive menu has been removed.
```
daijin install docker <image> <tag> [--backend proot] [--name NAME]
daijin install lxc <distro> <version> [--backend proot] [--name NAME]
daijin list
daijin run <name>
daijin remove <name>
daijin config container <name> [--backend proot] [--extra-args "args"] [--container-dir PATH]
daijin config mirror [show]
daijin config mirror set <docker|lxc> <url> [--global]
daijin config mirror unset <docker|lxc> [--global]
daijin config mirror reset [--global]
daijin register <name> <path> [--backend proot]
daijin clean-rootfs
daijin proot -r <dir> [-e "extra args"] [COMMAND...]
```
The `proot` backend is used. The package depends on `proot`; run `daijin help` for details.

# Mirror configuration:
Mirror sources can be configured in `$PREFIX/etc/daijin/config.json` (or `$HOME/.config/daijin/config.json`):
```json
{
  "docker_mirror": "registry-1.docker.io",
  "lxc_mirror": "images.linuxcontainers.org"
}
```
Environment variables `DAIJIN_DOCKER_MIRROR` and `DAIJIN_LXC_MIRROR` take precedence over the config file.

Mirror sources can also be managed with `daijin config mirror`:
```sh
daijin config mirror show
daijin config mirror set docker registry-1.docker.io
daijin config mirror set lxc images.linuxcontainers.org
daijin config mirror set docker https://mirror.example.com --global
daijin config mirror unset docker
daijin config mirror reset
```

#TODO: dummy files used by proot container are too old.

<p align="center">「意味をいくつ越えれば僕らは辿りつけるのかな</p>
<p align="center">愚かさでいい醜さでいい正しさのその先で君と手を取りたい」</p>
