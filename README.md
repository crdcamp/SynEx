# Overview

This project syncs individual directories of the user's choice to an external drive (*SynEx*), or any target directory of your choice. It's a complete overhaul of a [previous project](https://github.com/crdcamp/transfer-to-external-drive), where code compares the source and target directory trees, then updates the target to exactly match the source, thus copying new or changed files and removing any that no longer exist in the source.

# Usage

To get started with personal use, you'll want to clone the repo and adjust the source and target file paths found in [`main.c`](src/main.c) to your preferences:

* *Note: I considered making the file paths command-line arguments, yet for my purposes that just adds unnecessary additional typing in the terminal.*

```bash
git clone https://github.com/crdcamp/SynEx.git && cd SynEx
```


After you've defined your desired file paths, just make and run:

```bash
make && make run
```

# Limitations

* Only works on MacOS, but will eventually be cross-compatible with Linux in order to sync files with my other laptop over a network. Windows is not a future consideration.
* Since this is designed for my personal use, regular files, symlinks, and directories are the only supported file types. Throw anything else at it and the code will exit with an error code.
* A GUI is a potential consideration way down the line, but not any time soon, as I'll need to make specialized interfaces for both MacOS and Linux.
