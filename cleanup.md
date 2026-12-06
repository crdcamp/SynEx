# Cleanup
- [ ] Convert file type declaration into a single string created from a type function and use switch statements based on file type instead of if/else.
- [ ] Determine if the `t == NULL` and `s == NULL` sections need recursive calls (I'm pretty sure they do).
- [ ] Convert unregognized file type handling into a function  in `s` and `t` == NULL cases.
- [ ] Change all "if, then, else" cases to `?` syntax.
- [ ] You might need to add deletion of the target directory if you're copying over am empty source directory
- [ ] Figure out how to fix the issue with double slashes `//` in the source file. This doesn't seem to be causing any issues as of now, but it's worth addressing for OCD purposes regardless.
- [ ] `skip_apple_files()` needs a way to handle spotlight files that precede with `._`
- [ ] Declare the array of file names used in `skip_apple_files()` in a header as a constant or just in main to avoid redeclaring and recalculating the size each time it's called. Also calculate the size of of the array once and pass it to `skip_apple_files()` as a parameter.
- [ ] You need a more certain way of determining if a directory is empty.
- [ ] Double check that all branches have an else condition for error handling
- [ ] Double check that `continue` is in every spot it needs to be.
- [ ] There are also likely performance improvements to be found by checking next entries in the current directory to find out if they already exist. Currently, you're likely deleting entries in the target that might already exist in the source. I'm almost certain Claude was wrong on that one.
- [ ] Change binary name from `main` to `sync`
- [ ] Figure out additional opportunities for performance gains. Now that the structure is in place, there's definitely LOT more performance to be found.
- [ ] Thoroughly test this with your external drive.
- [x] Simplify `(s->fts_statp->st_mtime == t->fts_statp->st_mtime)` by just making the else case overwriting the file. No need to check both < and > if the file edit times are different.
- [x] Cleanup `char *` declarations used with `file_path_concatenate`. You're redeclaring and reusing a bunch of variables that already exist. Could be narrowed down to just a few declarations instead.
- [x] Remove file type checking for files with the same name. File extensions show up in the file name, so there's no need to check the target's type.
- [x] Determine how to handle files with matching names and non-matching file types.
- [x] Test if `file_copy()` actually works for empty directories.
- [x] **THIS IS THE MOST IMPORTANT ISSUE:** The deeper mistake is requiring s and t to be the same type in the < and > branches. When the names differ, the two entries are unrelated. < means copy s based on s's type alone. > means delete t based on t's type alone. Type mismatch only matters when names are equal.

# AI Review Recommendations
**A bad source path wipes the target**:
- `fts_open()` doesn't fail on a nonexistent path, and `fts_children()` returns `NULL` with `errno == 0` for a nonexistent path, a regular file, and an empty directory alike.
- In other words, if the source path is a type or an unmounted drive, the errno check passes, `source_children` is `NULL`, and the `s == NULL` branch deletes everything in the target.
- The fix is to check the entry you already read and then ignore (and stop relying on) `errno` after `fts_read()`:

```c
FTSENT *head = fts_read(handle);
if (head == NULL || head->fts_info != FTS_D) { /* error + exit */ }
```

**The else if chain is attached to the wrong if. Your final else if (s_dir_pop && !t_dir_pop) ... chain hangs off if (string_comparison > 0), not the whole comparison.**

Consequences:

- If `cmp > 0` and the types differ (target-only directory, next source entry is a file), no inner branch matches, the chain is skipped, nothing advances, and the loop spins forever allocating arena strings.
- If `cmp < 0` and the types differ, the "different types" handler fires for two entries with different names.

**st_size doesn't tell you whether a directory is empty.**

**Lines 165-173. fts_close(NULL) is a crash, and if the target open fails, source_handle leaks. Per #1, those NULL checks also protect almost nothing.**

**fts_path on children. In BSD fts it points at the handle's shared path buffer, which holds the directory path only because you never call fts_read again. It works by accident. Use source_directory / target_directory, as you already do on line 191.**

# FINAL REQUIREMENT

Adjust the code to intake multiple source directories. This would likely require some rewriting to ensure other directory rewrites are not deleting things that shouldn't be deleted.

Once that's complete, delete all print statements.
