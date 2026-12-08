# Overview

One thing I learned during this project: ["If you don't understand the data, you don't understand the problem"](https://www.youtube.com/watch?v=rX0ItVEVjHc).

This is my first serious systems programming project designed to sync individual directories on my laptop to an external hard drive. It is meant to vastly improve its [previous version](https://github.com/crdcamp/transfer-to-external-drive) with more advanced implementations such as recursion, a small memory arena implementation, and a lot of file management. In hindsight, this should be called `sync-to-external-drive`, but I unfortunately can't rename this repository.

**This code currently only works on MacOS**, but will eventually be cross-compatible with Linux in order to sync files with my other laptop over a network.

While the previous version simply used system calls to the `cp` command, this one gets a lot more technical and a **lot** faster, with the main bottleneck being the speed that my USB C output can transmit data.

# Usage

To get started with personal use, you'll want to clone the repo and adjust the files path found in [`main.c`](src/main.c) to your preferences.

```bash
git clone https://github.com/crdcamp/transfer-to-external-drive-v2.git
cd transfer-to-external-drive-v2
```

The paths are hard-coded for now, since they won't be changing for my use cases. A GUI is a potential consideration way down the line, but not any time soon.

After you've defined your desired file paths, just make and run:

```bash
make && make run
```
