# Cleanup
- [ ] Convert `target_dirs` in `main.c` to a base bath where the file paths are created based on the source paths.
- [ ] Convert `pre_handling` to intake an array of source file paths and a single target path, rather than calling it in a for loop.
- [ ] `main` needs to check if we're dealing with an external drive or not. If we are, we need to check if the external drive is connected before attempting to do anything with it (this should be pretty simple).
- [ ] You need to be able to spot file renames. If it's just the file name that changes, then just change the name of the target file name. You're currently overwriting entire files if something as simple as a name change occurs.
- [ ] Change `file_type` function to a switch statement.
- [ ] Get rid of `dirent` library usage and replace with `fts`. No need to include an entire library to do something that a currently included library can already do.
- [ ] Consider moving the relevant `main.c` functions into `sync.c`
- [ ] Figure out if you can print the errors without that massive struct in [`sync.h`](include/sync.h).
- [ ] Consider treating empty directories and files as the same thing (might not want to do this for future implementations).
