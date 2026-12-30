# Debian / Ubuntu package

Build the `.deb` from the repository root:

```sh
packaging/debian/build-deb.sh
```

This produces `dist/study-timer_1.9.1_amd64.deb`.

Install it on Ubuntu 24.04 or newer:

```sh
sudo apt install ./dist/study-timer_1.9.1_amd64.deb
```

Then launch **Study Timer** from the applications menu, or run
`study-timer` in a terminal.

Remove it with:

```sh
sudo apt remove study-timer
```
