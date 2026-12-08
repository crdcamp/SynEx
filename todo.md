# To Do
- [ ] Add a final pass for cleanup after individual directories have been handled. This might need to be its own function that just takes the source directories, puts them into one directory, and compares that directory to the target directory after `directories_sync()` is called.
- [ ] Convert `pre_handling` to intake an array of file paths, rather than calling it in a for loop.
- [ ] `main` needs to check if we're dealing with an external drive or not. If we are, we need to check if the external drive is connected before attempting to do anything with it (this should be pretty simple).
- [ ] Find out if there's a way to spot file name changes. If it's just the file name that changes, then just change the name of the target file name.
- [ ] Convert `target_dirs` in `main.c` to a base bath where the file paths are created based on the source paths.
- [ ] Cleanup main function to be more flexible and automated for handling multiple directories.
- [ ] Figure out if you can print the errors without that massive struct.
- [ ] Consider treating empty directories and files as the same thing (might not want to do this for future implementations).
- [ ] Figure out additional opportunities for performance gains. Now that the structure is in place, there's definitely LOT more performance to be found.
