#include "../include/sync.h"
#include "../include/arena.h"
#include <fts.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

// Pass to `fts_open()` to sort files alphabetically
int by_name(const FTSENT **a, const FTSENT **b) {
    return strcmp((*a)->fts_name, (*b)->fts_name);
}

// Create a NULL-terminated list of children files/directories for a given directory.
FTSENT *children_get_list(FTS *handle) {
    errno = 0; // Always set to 0 in a function, since errno can be edited by other operations
    // If `fts_info` returns as FTS_DNR, FTS_ERR or FTS_NS, that will set the external `errno`
    FTSENT *list_head = fts_read(handle); // Handle has the be read before being passed to `fts_children`
    if (errno != 0) {
        printf("Error: %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }
    FTSENT *children_list = fts_children(handle, 0);
    if (errno != 0) {
        printf("Error: %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }

    return children_list;
}

/*
Provide a scratch arena, base path, and file name to concatenate
the base path and file name to create a full path using the scratch arena.
It is recommended to reset the scratch arena after the file path is no longer needed.
*/
char *file_path_concatenate(Arena *arena_scratch, char *base_path, char *file_name) {
    char *file_name_array[3] = {base_path, "/", file_name};
    char *file_path = arena_string_concat(arena_scratch, file_name_array, 3);

    return file_path;
}

// Copy a single file
void file_copy(const char *source, const char *target) {
    if (copyfile(source, target, NULL, COPYFILE_DATA | COPYFILE_STAT | COPYFILE_NOFOLLOW) != 0) {
        printf("Error: %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }
    return;
}

// Delete a single file
void file_delete(char *file_path) {
    if (remove(file_path) != 0) {
        printf("`file_delete` error: %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }
    return;
}

// Recursively copy a directory and all of its contents. Overwrites if names are the same
void directory_copy(const char *source, const char *target) {
    if (copyfile(source, target, NULL, COPYFILE_DATA | COPYFILE_STAT | COPYFILE_RECURSIVE | COPYFILE_NOFOLLOW) != 0) {
        printf("`directory_copy` error: %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }
    return;
}

// Recursively delete a directory and all of its contents
void directory_delete(char *file_path) {
    char *paths[2] = {file_path, NULL};
    FTS *handle = fts_open(paths, FTS_PHYSICAL | FTS_NOCHDIR, NULL);
    if (handle == NULL) {
        printf("`directory_delete` error: %s\n", strerror(errno));
        exit(EXIT_FAILURE);
    }

    FTSENT *entry;
    // Note: `fts_read` automatically recurses through the entire directory
    while ((entry = fts_read(handle)) != NULL) {
        // Skip directories to empty them before attempting to delete them,
        // since `remove` only works on empty directories
        // `fts_read` will recurse back to the empty directories and handle them
        if (entry->fts_info == FTS_D) continue;

        if (entry->fts_info == FTS_DNR || entry->fts_info == FTS_ERR || entry->fts_info == FTS_NS) {
            fprintf(stderr, "directory_delete error: %s: %s\n", entry->fts_path, strerror(entry->fts_errno));
            exit(EXIT_FAILURE);
        }
        // Deliberately didn`t call `file_delete` here to keep things separate. Ya neva know...
        if (remove(entry->fts_path) != 0) {
            printf("`directory_delete` error: %s\n", strerror(errno));
            exit(EXIT_FAILURE);
        }
    }
    fts_close(handle);
}

// Skip Apple-specific files to avoid future compatability issues
FTSENT *skip_apple_files(FTSENT *entry) {
    char *apple_files[] = {".DS_Store", ".Spotlight-V100", ".fseventsd", ".Trashes"};
    size_t apple_files_size = sizeof(apple_files) / sizeof(apple_files[0]);

    while (entry != NULL) {
        bool is_apple = false;
        for (size_t i = 0; i < apple_files_size; i++) {
            if (strcmp(entry->fts_name, apple_files[i]) == 0) {
                printf("Apple file `%s` found. Skipping\n\n", apple_files[i]);
                is_apple = true;
                break;
            }
        }
        if (!is_apple) break;
        entry = entry->fts_link;
    }
    return entry;
}

// File type checks
bool is_a_directory_populated(FTSENT *entry) {
    if ((entry != NULL) &&
        (entry->fts_info == FTS_D) &&
        (entry->fts_statp->st_size > 0)) return true;
    else return false;
}
bool is_a_directory_empty(FTSENT *entry) {
    if ((entry != NULL) &&
        (entry->fts_info == FTS_D) &&
        (entry->fts_statp->st_size == 0)) return true;
    else return false;
}
bool is_a_file_or_symlink(FTSENT *entry) {
    if ((entry != NULL) && entry->fts_info == FTS_F) return true;
    else if ((entry != NULL) && entry->fts_info == FTS_SL) return true;
    else return false;
}




///////////////////////////
///// REWRITE SECTION /////
///////////////////////////
void test_directories_sync(Arena *arena_scratch, char *source_directory, char *target_directory) {
    // TODO: When this function is fully functional, change this to "Sync complete"
    if (source_directory == NULL || target_directory == NULL) {
        if (source_directory == NULL) {
            printf("End of source directory found for current recursion\n");
        }
        if (target_directory == NULL) {
            printf("End of target directory found for current recursion\n");
        }
        return;
    }

    // Rewind to this point on exit instead of resetting to 0. A reset to 0 in a child call
    // would clobber the parent's `source_directory`/`target_directory` strings, which live in this arena
    size_t arena_mark = arena_scratch->current_offset;

    char *source_directory_fts[] = {source_directory, NULL};
    char *target_directory_fts[] = {target_directory, NULL};

    FTS *source_handle = fts_open(source_directory_fts, FTS_PHYSICAL, by_name);
    if (source_handle == NULL) {
        fts_close(source_handle);
        return;
    }
    FTS *target_handle = fts_open(target_directory_fts, FTS_PHYSICAL, by_name);
    if (target_handle == NULL)  {
        fts_close(target_handle);
        return;
    }

    FTSENT *source_children = children_get_list(source_handle);
    FTSENT *target_children = children_get_list(target_handle);

    FTSENT *s = source_children;
    FTSENT *t = target_children;
    while (s != NULL || t != NULL) {
        s = skip_apple_files(s);
        t = skip_apple_files(t);

        // If `t` is NULL, that means all the remaining source files are not in the target directory
        // So, we copy the remaining files in the current source directory to the target directory, and advance only `s`
        if (t == NULL) {
            while (s != NULL) {
                s = skip_apple_files(s);
                if (s == NULL) break;
                char *source_path_copy = file_path_concatenate(arena_scratch, s->fts_path, s->fts_name);
                char *target_path_copy = file_path_concatenate(arena_scratch, target_directory, s->fts_name);
                if (is_a_directory_populated(s)) {
                    printf("Source copy path:    %s\n", source_path_copy);
                    printf("Target copy path:    %s\n\n", target_path_copy);
                    //directory_copy(source_directory, target_directory);
                }
                else if (is_a_file_or_symlink(s)) {
                    printf("Copying source file: %s\n", source_path_copy);
                    printf("Into target file:    %s\n\n", target_path_copy);
                    //file_copy(source_path_copy, target_path_copy);
                }
                else if (is_a_directory_empty(s)) {
                    // This wont print for some reason, but it seems to be working
                    printf("EMPTY SOURCE: %s\nCopying to target\n\n", source_path_copy);
                    //file_copy(source_path_copy, target_path_copy);
                }

                // ADD ERROR HANDLING FOR UNRECOGNIZED FILE TYPES HERE

                s = s->fts_link;
            }
        }
        // If `s` is NULL, that means all the remaining target files are not in the source directory
        // So, we delete the remaining files in the current target directory, and advance only `t`
        if (s == NULL) {
            while (t != NULL) {
                t = skip_apple_files(t);
                if (t == NULL) break;
                char *source_path_delete = file_path_concatenate(arena_scratch, source_directory, t->fts_name);
                char *target_path_delete = file_path_concatenate(arena_scratch, t->fts_path, t->fts_name);
                printf("Source delete path:        %s\n", source_path_delete);
                printf("Target delete path:        %s\n", target_path_delete);
                if (is_a_directory_populated(t)) {
                printf("Deleting target directory: %s\n\n", target_path_delete);
                    //directory_delete(target_path_delete);
                }
                else if (is_a_file_or_symlink(t)) {
                    printf("Deleting target file:      %s\n\n", target_path_delete);
                    //file_delete(target_path_delete);
                }
                // This wont print for some reason, but it seems to be working
                else if (is_a_directory_empty(t)) {
                    printf("EMPTY TARGET: %s\nCopying to target\n\n", source_path_delete);
                    //file_delete(target_path_delete);
                }

                // ADD ERROR HANDLING FOR UNRECOGNIZED FILE TYPES HERE

                t = t->fts_link;
            }
        }
        // Otherwise, `s` and `t` are not NULL and we can use string comparisons
        else {
            // There's gotta be a better way to do this file type checking
            bool s_dir_pop = is_a_directory_populated(s);
            bool t_dir_pop = is_a_directory_populated(t);
            bool s_file_or_symlink = is_a_file_or_symlink(s);
            bool t_file_or_symlink = is_a_file_or_symlink(t);
            bool s_dir_empty = is_a_directory_empty(s);
            bool t_dir_empty = is_a_directory_empty(t);

            int string_comparison = strcmp(s->fts_name, t->fts_name);
            char *source_path = file_path_concatenate(arena_scratch, s->fts_path, s->fts_name);
            char *target_path = file_path_concatenate(arena_scratch, t->fts_path, t->fts_name);
            char *target_path_copy = file_path_concatenate(arena_scratch, t->fts_path, s->fts_name);

            // If both files have the same name...
            if (string_comparison == 0) {
                // ... and both are directories with data in them...
                if (s_dir_pop && t_dir_pop) {
                    // Skip to the next entry by moving both pointers forward and leave it to the next recursion
                    printf("Source: %s\nand\n", source_path);
                    printf("Target: %s\n", target_path);

                    printf("Are both directories and have the same name. Recursing into both\n\n");
                    // We only want to recurse into directories that have matching names
                    // Otherwise... it wouldn't make any sense to recurse!
                    test_directories_sync(arena_scratch, source_path, target_path);
                    s = s->fts_link;
                    t = t->fts_link;
                    continue;
                }
                // Otherwise, if both are regular files or both are symlinks
                else if (s_file_or_symlink && t_file_or_symlink) {
                    // And the source and target have the same last edit date, skip over them. Nothing to do here
                    if (s->fts_statp->st_mtime == t->fts_statp->st_mtime) {
                        printf("Source: %s\n", source_path);
                        printf("Target: %s\n", target_path);
                        printf("Are both files or symlinks and have the same edit time. Moving both pointers forward\n\n");
                        s = s->fts_link;
                        t = t->fts_link;
                        continue;
                    }
                    // Otherwise, if the source was edited more recently than the target, or the target was edited more recently than the source,
                    // overwrite the source to the target, regardless if the target was edited more recently
                    else if ((s->fts_statp->st_mtime > t->fts_statp->st_mtime) ||
                        (s->fts_statp->st_mtime < t->fts_statp->st_mtime)) {
                            printf("Source: %s\n", source_path);
                            printf("Target: %s\n", target_path);
                            printf("Are both files and one was edited more recently than the other. Overwriting source to target\n\n");
                            //file_copy(source_path, target_path_copy);
                            s = s->fts_link;
                            t = t->fts_link;
                            continue;
                    }
                }
            }


            // START THIS OVER FROM THE TOP AND COMMENT EACH INSTANCE YOU NEED TO HANDLE
            // If `string_comparison` < 0, that means the file is in the source, and not the target
            // So, we copy the source to the target and advance only `s`
            if (string_comparison < 0) {
                // Don't forget to figure out how to narrow down these file path into
                // single definitions, rather than separate ones for each logical branch
                char *source_path_copy = file_path_concatenate(arena_scratch, s->fts_path, s->fts_name);
                char *target_path_copy = file_path_concatenate(arena_scratch, t->fts_path, s->fts_name);
                printf("Not implemented\n");
                // If they're both populated directories:
                // copy the source to the target
                // Move only source pointer
                // continue
                if (s_dir_pop && t_dir_pop) {
                    printf("Source: %s/%s\n", s->fts_path, s->fts_name);
                    printf("Target: %s/%s\n", t->fts_path, t->fts_name);
                    printf("Are both populated directories. The source file is not in the target directory. Copying source to target\n\n");
                    directory_copy(source_path_copy, target_path_copy);
                    s = s->fts_link;
                    continue;
                }

                // If they're both regular files/symlinks:
                // copy the source to the target
                // Move only the source pointer
                // continue
                else if (s_file_or_symlink && t_file_or_symlink) {
                    printf("Source: %s/%s\n", s->fts_path, s->fts_name);
                    printf("Target: %s/%s\n", t->fts_path, t->fts_name);
                    printf("Are both files or symlinks. The source file is not in the target directory. Copying source to target\n\n");
                    file_copy(source_path_copy, target_path_copy);
                    s = s->fts_link;
                    continue;
                }

                // If they're both unpopulated directories
                // copy the source to the target
                // Move only the source pointer
                // continue
                else if (s_dir_empty && t_dir_empty) {
                    printf("Source: %s/%s\n", s->fts_path, s->fts_name);
                    printf("Target: %s/%s\n", t->fts_path, t->fts_name);
                    printf("Are both empty directories. The source file is not in the target directory. Copying source to target\n\n");
                    file_copy(source_path_copy, target_path_copy);
                    s = s->fts_link;
                    continue;
                }
            }

            // If `string_comparison` > 0 and they're the same file type, that means the file is in the target, and not the source
            // So, we delete the target file and advance only `t`
            if (string_comparison > 0) {
                char *target_path_delete = file_path_concatenate(arena_scratch, t->fts_path, t->fts_name);
                printf("Not implemented\n");
                if (s_dir_pop && t_dir_pop) {
                    printf("Source: %s/%s\n", s->fts_path, s->fts_name);
                    printf("Target: %s/%s\n", t->fts_path, t->fts_name);
                    printf("Are both populated directories. The target file is not in the source directory. Deleting target\n\n");
                    directory_delete(target_path_delete)
                    t = t->fts_link;
                    continue;
                }
                else if (s_file_or_symlink && t_file_or_symlink) {
                    printf("Source: %s/%s\n", s->fts_path, s->fts_name);
                    printf("Target: %s/%s\n", t->fts_path, t->fts_name);
                    printf("Are both files or symlinks. The target file is not in the source directory. Deleting target\n\n");
                    file_delete(target_path_delete);
                    t = t->fts_link;
                    continue;
                }
                else if (s_dir_empty && t_dir_empty) {
                    printf("Source: %s/%s\n", s->fts_path, s->fts_name);
                    printf("Target: %s/%s\n", t->fts_path, t->fts_name);
                    printf("Are both empty directories. The target file is not in the source directory. Deleting target\n\n");
                    file_delete(target_path_delete);
                    t = t->fts_link;
                    continue;
                }
            }

            /////////////////////////////////////////////////////
            ///// UNMATCHED FILE HANDLING AND ERROR HANDLING/////
            /////////////////////////////////////////////////////
            // THIS COULD DEFINITELY BE SIMPLIFIED. Just gonna leave as is for now
            // YOU ALSO NEED TO ADD HANDLING FOR DIRECTORY VS FILE DELETION
            // For now, you're just using `directory_delete()` instead of checking
            // if the delete target is a file or directory
            else if (s_dir_pop && !t_dir_pop) {
                printf("Source: %s\n", source_path);
                printf("Target: %s\n", target_path);
                printf("Are different types: %s and %s\n", FTS_INFO_NAME(s->fts_info), FTS_INFO_NAME(t->fts_info));
                printf("Deleting target path: %s\n", target_path);
                // Delete the target file
                directory_delete(target_path);
                // Overwrite the source file
                target_path = file_path_concatenate(arena_scratch, t->fts_path, s->fts_name);
                printf("Overwriting to: %s\n\n", target_path);
                directory_copy(source_path, target_path);
                // Move both pointers forward
                s = s->fts_link;
                t = t->fts_link;
                continue;
            }
            else if (s_file_or_symlink && !t_file_or_symlink) {
                printf("Source: %s\n", source_path);
                printf("Target: %s\n", target_path);
                printf("Are different types: %s and %s\n", FTS_INFO_NAME(s->fts_info), FTS_INFO_NAME(t->fts_info));
                printf("Deleting target path: %s\n", target_path);
                // Delete the target file
                directory_delete(target_path);
                // Overwrite the source file
                target_path = file_path_concatenate(arena_scratch, t->fts_path, s->fts_name);
                printf("Overwriting to: %s\n\n", target_path);
                file_copy(source_path, target_path);
                // Move both pointers forward
                s = s->fts_link;
                t = t->fts_link;
                continue;
            }
            else if (s_dir_empty && !t_dir_empty) {
                printf("Source: %s\n", source_path);
                printf("Target: %s\n", target_path);
                printf("Are different types: %s and %s\n", FTS_INFO_NAME(s->fts_info), FTS_INFO_NAME(t->fts_info));
                printf("Deleting target path: %s\n", target_path);
                // Delete the target file
                directory_delete(target_path);
                // Overwrite the source file
                target_path = file_path_concatenate(arena_scratch, t->fts_path, s->fts_name);
                printf("Overwriting to: %s\n\n", target_path);
                file_copy(source_path, target_path);
                // Move both pointers forward
                s = s->fts_link;
                t = t->fts_link;
                continue;
            }
            else {
                source_path = file_path_concatenate(arena_scratch, s->fts_path, s->fts_name);
                target_path = file_path_concatenate(arena_scratch, t->fts_path, t->fts_name);
                printf("Source: %s\n", source_path);
                printf("Target name: %s\n", target_path);
                printf("ERROR: UNHANDLED TYPE: %s (s info=%s, t info=%s)\n",
                        source_path,
                        FTS_INFO_NAME(s->fts_info),
                        FTS_INFO_NAME(t->fts_info));
                exit(EXIT_FAILURE);
            }
        }
    }

    // Cleanup
    fts_close(source_handle);
    fts_close(target_handle);

    // Free everything this call allocated, and nothing belonging to the caller
    arena_scratch->current_offset = arena_mark;
}
