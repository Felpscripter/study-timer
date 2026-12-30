# Debian / Ubuntu package

Build the `.deb` from the repository root:

```sh
packaging/debian/build-deb.sh
```

This produces `dist/study-timer_1.10.2_amd64.deb`. The package is built
on Ubuntu 22.04 (Qt 6.2, glibc 2.35) and installs on Ubuntu 22.04 and
newer, including 24.04 and 26.04.

The Qt 6 dependencies come from the **universe** repository, which must
be enabled:

```sh
sudo add-apt-repository universe
sudo apt update
```

Install it with:

```sh
sudo apt install ./dist/study-timer_1.10.2_amd64.deb
```

Then launch **Study Timer** from the applications menu, or run
`study-timer` in a terminal.

Remove it with:

```sh
sudo apt remove study-timer
```
