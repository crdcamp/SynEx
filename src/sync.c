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

void entry_copy(Arena *arena_scratch, FTSENT *source_entry, char *target_directory) {
    char *source_path = file_path_concatenate(arena_scratch, source_entry->fts_path, source_entry->fts_name);
    char *target_path = file_path_concatenate(arena_scratch, target_directory, source_entry->fts_name);

    // If source is a directory, copy the contents recursively
    if (source_entry->fts_info == FTS_D) {
        if (copyfile(source_path, target_path, NULL,
                     COPYFILE_DATA | COPYFILE_STAT | COPYFILE_RECURSIVE | COPYFILE_NOFOLLOW) != 0) {
            fprintf(stderr, "`directory_copy` error: %s -> %s: %s\n", source_path, target_path, strerror(errno));
            exit(EXIT_FAILURE);
        }
        return;
    }
    // If source is a file or symlink, copy just that entry
    if (source_entry->fts_info == FTS_F ||
        source_entry->fts_info == FTS_SL) {
        if (copyfile(source_path, target_path, NULL,
                     COPYFILE_DATA | COPYFILE_STAT | COPYFILE_NOFOLLOW) != 0) {
            fprintf(stderr, "`file_copy` error: %s -> %s: %s\n", source_path, target_path, strerror(errno));
            exit(EXIT_FAILURE);
        }
        return;
    }

    fprintf(stderr, "ERROR: UNHANDLED TYPE: %s (info=%s)\n",
            source_path,
            FTS_INFO_NAME(source_entry->fts_info));
    exit(EXIT_FAILURE);
}

void entry_delete(Arena *arena_scratch, FTSENT *entry) {
    char *path = file_path_concatenate(arena_scratch, entry->fts_path, entry->fts_name);
    // If it's a directory, delete recursively
    if (entry->fts_info == FTS_D) {
        char *paths[2] = {path, NULL};
        FTS *handle = fts_open(paths, FTS_PHYSICAL | FTS_NOCHDIR, NULL);
        if (handle == NULL) {
            fprintf(stderr, "`directory_delete` error: %s: %s\n", path, strerror(errno));
            exit(EXIT_FAILURE);
        }
        FTSENT *node;
        // Note: `fts_read` automatically recurses through the entire directory
        while ((node = fts_read(handle)) != NULL) {
            // Skip directories on the way down (FTS_D). `fts_read` returns to each one
            // after its contents are gone (FTS_DP), at which point `remove` works on it
            if (node->fts_info == FTS_D) continue;
            if (node->fts_info == FTS_DNR || node->fts_info == FTS_ERR || node->fts_info == FTS_NS) {
                fprintf(stderr, "`directory_delete` error: %s: %s\n", node->fts_path, strerror(node->fts_errno));
                exit(EXIT_FAILURE);
            }
            if (remove(node->fts_path) != 0) {
                fprintf(stderr, "`directory_delete` error: %s: %s\n", node->fts_path, strerror(errno));
                exit(EXIT_FAILURE);
            }
        }
        fts_close(handle);
        return;
    }

    // If it's a file or symlink, just delete it
    if (entry->fts_info == FTS_F ||
        entry->fts_info == FTS_SL) {
        if (remove(path) != 0) {
            fprintf(stderr, "`file_delete` error: %s: %s\n", path, strerror(errno));
            exit(EXIT_FAILURE);
        }
        return;
    }

    fprintf(stderr, "ERROR: UNHANDLED TYPE: %s (info=%s)\n",
            path,
            FTS_INFO_NAME(entry->fts_info));
    exit(EXIT_FAILURE);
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
bool is_a_file(FTSENT *entry) {
    if ((entry != NULL) && entry->fts_info == FTS_F) return true;
    else return false;
}
bool is_a_symlink(FTSENT *entry) {
    if ((entry != NULL) && entry->fts_info == FTS_SL) return true;
    else return false;
}
// Might wanna make this return a struct containing the relevant information
// since we don't wanna have to rerun all these checks
// ... Might be a good idea to implement that for the above checks
// as well. These could all maybe be culminated into one function that
// returns one struct
// The reuse of this struct could also maybe save some additional processing...
// think carefully before implementing though. Could just overcomlicate things
bool different_file_types(FTSENT *source, FTSENT *target) {
    if (is_a_directory_populated(source) && !is_a_directory_populated(target)) return true;
    else if (is_a_file(source) && !is_a_file(target)) return true;
    else if (is_a_symlink(source) && !is_a_symlink(target)) return true;
    else if (is_a_directory_empty(source) && !is_a_directory_empty(target)) return true;
    else return false;
}

/*
Visit each depth level of the source and target directory paths
to ensure the target directory is synced with the source directory.
The target directory is edited in-place and deletes/updates
files according to the source directory`s file hierarchy structure.
A scratch arena must be provided for string operations.
*/

void directories_sync(Arena *arena_scratch, char *source, char *target) {
    size_t checkpoint = arena_checkpoint(arena_scratch); // Checkpoint for resetting arena between recursions
    printf("Syncing source directory `%s` with target directory `%s`\n", source, target);

    // Open the source and target directories while sorting them `by_name`
    // TODO: Need more verbose error handling and messaging here
    char *source_fts[2] = {source, NULL};
    char *target_fts[2] = {target, NULL};
    FTS *source_handle = fts_open(source_fts, FTS_PHYSICAL, by_name);
    if (source_handle == NULL) {
        perror("fts_open");
        exit(EXIT_FAILURE);
    }
    FTS *target_handle = fts_open(target_fts, FTS_PHYSICAL, by_name);
    if (target_handle == NULL) {
        perror("fts_open");
        exit(EXIT_FAILURE);
    }

    // NOTE: THESE NULL CHECKS MIGHT CAUSE ISSUES WHEN ACTUALLY RECURSING
    // YOU NEED A BASE CASE DON`T FORGET
    // REVISE THIS PRINT STATEMENT. It will convey incorrect information when recursing has been implemented
    // Create a linked list of all files/directories in the current directory depth level
    FTSENT *source_children_list = children_get_list(source_handle);
    if (source_children_list == NULL) {

        printf("Error: An empty source directory was provided\n");

        fts_close(source_handle);
        fts_close(target_handle);
        return;
    }

    // IMPORTANT NOTE: Doing the empty directory check properly would require some research on
    // error handling. So, we`re gonna do it the incorrect way for now and just
    // treat NULL as an empty directory (likely an unsafe practice)
    FTSENT *target_children_list = children_get_list(target_handle);
    if (target_children_list == NULL) {

        printf("Copying source directory `%s` to empty target directory `%s`...\n", source, target);

        char *source_array[2] = {source, "/"};
        char *source_slash = arena_string_concat(arena_scratch, source_array, 2);
        directory_copy(source_slash, target);

        arena_rewind(arena_scratch, checkpoint);
        fts_close(source_handle);
        fts_close(target_handle);
        return;
    }

    // Iterate through the `source_children_list` and the `target_children_list` at the same time
    FTSENT *source_ptr = source_children_list;
    FTSENT *target_ptr = target_children_list;
    while (source_ptr != NULL || target_ptr != NULL) {
        // If `target_ptr` is NULL, that means all the remaining source files are not in the target directory
        // So, we copy the rest of the files in the current source directory to the target directory
        // Advance only `source_ptr`
        if (target_ptr == NULL) {
            while (source_ptr != NULL) {
                char *source_path_copy = file_path_concatenate(arena_scratch, source_ptr->fts_path, source_ptr->fts_name);
                char *target_path_copy = file_path_concatenate(arena_scratch, target, source_ptr->fts_name);

                if (is_a_directory_populated(source_ptr)) {
                    printf("Copying source DIRECTORY '%s' to target '%s'\n", source_path_copy, target_path_copy);
                    directory_copy(source_path_copy, target_path_copy);
                }
                else if (is_a_file(source_ptr)) {
                    printf("Copying source FILE '%s' to target '%s'\n", source_path_copy, target_path_copy);
                    file_copy(source_path_copy, target_path_copy);
                }
                source_ptr = source_ptr->fts_link;
            }
            continue;
        }
        // If `source_ptr` is NULL, that means all remaining target files are not in the source directory
        // So, we delete the rest of the files in the current target directory
        // Advance only `target_ptr`
        if (source_ptr == NULL) {
            while (target_ptr != NULL) {
                char *target_path_copy = file_path_concatenate(arena_scratch, target_ptr->fts_path, target_ptr->fts_name);
                if (is_a_directory_populated(target_ptr)) {
                    printf("Deleting DIRECTORY `%s`\n", target_path_copy);
                    directory_delete(target_path_copy);
                }
                else if (is_a_file(target_ptr)) {
                    printf("Deleting FILE `%s`\n", target_path_copy);
                    file_delete(target_path_copy);
                }
                target_ptr = target_ptr->fts_link;
            }
            continue;
        }

        // Because there are no duplicates and the files are sorted alphabetically, we can use string comparisons here
        int string_comparison = strcmp(source_ptr->fts_name, target_ptr->fts_name);

        // If the file names are the same and...
        if (string_comparison == 0) {
            // both are directories, advance both pointers (leave further edits to the next recursion)
            // Both are directories: recurse into them
            if (is_a_directory_populated(source_ptr) && is_a_directory_populated(target_ptr)) {
                directories_sync(arena_scratch, source_ptr->fts_path, target_ptr->fts_path);

                source_ptr = source_ptr->fts_link;
                target_ptr = target_ptr->fts_link;

                continue;
            }
            // both are files and they have the same last modification time, advance both pointers
            if (is_a_file(source_ptr) && is_a_file(target_ptr) &&
                (source_ptr->fts_statp->st_mtime == target_ptr->fts_statp->st_mtime)) {
                source_ptr = source_ptr->fts_link;
                target_ptr = target_ptr->fts_link;
                continue;
            }
            // both are files and the source file was edited more recently than the target file,
            // or the target file was edited more recently than the source,
            // overwrite the source file to the target regardless if the target was edited more recently
            if (is_a_file(source_ptr) && is_a_file(target_ptr) &&
                (source_ptr->fts_statp->st_mtime > target_ptr->fts_statp->st_mtime) ||
                    (source_ptr->fts_statp->st_mtime < target_ptr->fts_statp->st_mtime)) {
                char *source_path_copy = file_path_concatenate(arena_scratch, source_ptr->fts_path, source_ptr->fts_name);
                char *target_path_copy = file_path_concatenate(arena_scratch, target_ptr->fts_path, target_ptr->fts_name);

                file_copy(source_path_copy, target_path_copy);
                source_ptr = source_ptr->fts_link;
                target_ptr = target_ptr->fts_link;
                continue;
            }
            // the source file is a file and the target file is a directory,
            // delete the target directory and copy the source file
            if (is_a_file(source_ptr) && is_a_directory_populated(target_ptr)) {
                char *target_path_delete = file_path_concatenate(arena_scratch, target_ptr->fts_path, target_ptr->fts_name);
                directory_delete(target_path_delete);

                char *source_path_copy = file_path_concatenate(arena_scratch, source_ptr->fts_path, source_ptr->fts_name);
                char *target_path_copy = file_path_concatenate(arena_scratch, target_ptr->fts_path, source_ptr->fts_name);
                file_copy(source_path_copy, target_path_copy);

                source_ptr = source_ptr->fts_link;
                target_ptr = target_ptr->fts_link;
                continue;
            }
            // the source file is a directory and the target file is a file,
            // delete the target file and copy the source directory
            if (is_a_directory_populated(source_ptr) && is_a_file(target_ptr)) {
                char *target_path_delete = file_path_concatenate(arena_scratch, target_ptr->fts_path, target_ptr->fts_name);
                file_delete(target_path_delete);

                char *source_path_copy = file_path_concatenate(arena_scratch, source_ptr->fts_path, source_ptr->fts_name);
                char *target_path_copy = file_path_concatenate(arena_scratch, target_ptr->fts_path, source_ptr->fts_name);
                directory_copy(source_path_copy, target_path_copy);

                source_ptr = source_ptr->fts_link;
                target_ptr = target_ptr->fts_link;
                continue;
            }
            // either file has an unsupported type
            if (!is_a_directory_populated(source_ptr) || !is_a_directory_populated(target_ptr) ||
                !is_a_file(source_ptr) || !is_a_file(target_ptr)) {
                char *source_path_copy = file_path_concatenate(arena_scratch, source_ptr->fts_path, source_ptr->fts_name);
                char *target_path_copy = file_path_concatenate(arena_scratch, target_ptr->fts_path, target_ptr->fts_name);
                fprintf(stderr,
                        "directories_sync: cannot sync `%s` with `%s`: unsupported file type "
                        "(source fts_info = %d, target fts_info = %d). "
                        "Only regular files and directories are supported (symlinks, sockets, FIFOs, and devices are not).\n",
                        source_path_copy, target_path_copy, source_ptr->fts_info, target_ptr->fts_info);
                exit(EXIT_FAILURE);
                }
        }

        // cmp < 0: the source name comes earlier alphabetically
        // cmp > 0: the source name comes later alphabetically
        // If `string_comparison` < 0, that means the file is in the source, and not the target
        // So, we copy the source to the target
        // Advance only `source_ptr`
        if (string_comparison < 0) {
            char *source_path_copy = file_path_concatenate(arena_scratch, source_ptr->fts_path, source_ptr->fts_name);
            if (is_a_directory_populated(source_ptr)) {
                char *target_path_copy = file_path_concatenate(arena_scratch, target, source_ptr->fts_name);
                directory_copy(source_path_copy, target_path_copy);
            }
            else if (is_a_file(source_ptr)) {
                char *target_path_copy = file_path_concatenate(arena_scratch, target, source_ptr->fts_name);
                file_copy(source_path_copy, target_path_copy);
            }
            else {
                fprintf(stderr,
                        "directories_sync: cannot sync `%s`: unsupported file type (fts_info = %d). "
                        "Only regular files and directories are supported (symlinks, sockets, FIFOs, and devices are not).\n",
                        source_path_copy, source_ptr->fts_info);
                exit(EXIT_FAILURE);
            }
            source_ptr = source_ptr->fts_link;
            continue;
        }

        // If `string_comparison` > 0 and they're the same file type, that means the file is in the target, and not the source
        // So, we delete the target file
        // Advance only `target_ptr`
        if (string_comparison > 0) {
            char *target_path_copy = file_path_concatenate(arena_scratch, target_ptr->fts_path, target_ptr->fts_name);
            if (is_a_directory_populated(target_ptr)) {
                directory_delete(target_path_copy);
            }
            else if (is_a_file(target_ptr)) {
                file_delete(target_path_copy);
            }
            else {
                fprintf(stderr,
                        "directories_sync: cannot sync `%s`: unsupported file type (fts_info = %d). "
                        "Only regular files and directories are supported (symlinks, sockets, FIFOs, and devices are not).\n",
                        target_path_copy, target_ptr->fts_info);
                exit(EXIT_FAILURE);
            }
            target_ptr = target_ptr->fts_link;
            continue;
        }
    }

    // NOTE: When you add recursion: create a function that returns a pointer to the next directory string
    // that will be passed here. Then call this function in the recursion call
    arena_rewind(arena_scratch, checkpoint);
    fts_close(source_handle);
    fts_close(target_handle);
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
                char *source_path_copy = file_path_concatenate(arena_scratch, s->fts_path, s->fts_name);
                char *target_path_copy = file_path_concatenate(arena_scratch, target_directory, s->fts_name);
                if (is_a_directory_populated(s)) {
                    printf("Source copy path:    %s\n", source_path_copy);
                    printf("Target copy path:    %s\n\n", target_path_copy);
                    //directory_copy(source_directory, target_directory);
                    test_directories_sync(arena_scratch, source_path_copy, target_path_copy);
                }
                else if (is_a_file(s) || is_a_symlink(s)) {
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
                char *source_path_delete = file_path_concatenate(arena_scratch, source_directory, t->fts_name);
                char *target_path_delete = file_path_concatenate(arena_scratch, t->fts_path, t->fts_name);
                printf("Source delete path:        %s\n", source_path_delete);
                printf("Target delete path:        %s\n", target_path_delete);
                if (is_a_directory_populated(t)) {
                printf("Deleting target directory: %s\n\n", target_path_delete);
                    //directory_delete(target_path_delete);
                    test_directories_sync(arena_scratch, source_path_delete, target_path_delete);
                }
                else if (is_a_file(t) || is_a_symlink(t)) {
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
            bool s_dir_empty = is_a_directory_empty(s);
            bool t_dir_empty = is_a_directory_empty(t);
            bool s_file = is_a_file(s);
            bool t_file = is_a_file(t);
            bool s_symlink = is_a_symlink(s);
            bool t_symlink = is_a_symlink(t);

            bool different_types;
            if ((s_dir_pop && !t_dir_pop) ||
                (s_dir_empty && !t_dir_empty) ||
                (s_file && !t_file) ||
                (s_symlink && !t_symlink))
                    different_types = true;
            else different_types = false;

            int string_comparison = strcmp(s->fts_name, t->fts_name);
            char *source_path = file_path_concatenate(arena_scratch, s->fts_path, s->fts_name);
            char *target_path = file_path_concatenate(arena_scratch, t->fts_path, t->fts_name);

            // If both files have the same name...
            if (string_comparison == 0) {
                // ... and both are directories with data in them...
                if (s_dir_pop && t_dir_pop) {
                    // Skip to the next entry by moving both pointers forward and leave it to the next recursion
                    printf("Source: %s\nand\n", source_path);
                    printf("Target: %s\n", target_path);

                    printf("Are both directories and have the same name. Passing both file paths to next recursion\n\n");
                    test_directories_sync(arena_scratch, source_path, target_path);
                    s = s->fts_link;
                    t = t->fts_link;
                }
                // Otherwise, if both are regular files or both are symlinks
                else if ((s_file && t_file) ||
                         (s_symlink && t_symlink)) {
                    // And the source and target have the same last edit date, skip over them. Nothing to do here
                    if (s->fts_statp->st_mtime == t->fts_statp->st_mtime) {
                        printf("Source: %s\n", source_path);
                        printf("Target: %s\n", target_path);
                        printf("Are both files or symlinks and have the same edit time. Moving both pointers forward\n\n");
                        test_directories_sync(arena_scratch, source_path, target_path);
                        s = s->fts_link;
                        t = t->fts_link;
                    }
                    // Otherwise, if the source was edited more recently than the target, or the target was edited more recently than the source,
                    // overwrite the source to the target, regardless if the target was edited more recently
                    else if ((s->fts_statp->st_mtime > t->fts_statp->st_mtime) ||
                        (s->fts_statp->st_mtime < t->fts_statp->st_mtime)) {
                            printf("Source: %s\n", source_path);
                            printf("Target: %s\n", target_path);
                            printf("Are both files and one was edited more recently than the other. Overwriting source to target\n\n");
                            //file_copy(source_path, target_path);
                            test_directories_sync(arena_scratch, source_path, target_path);
                            s = s->fts_link;
                            t = t->fts_link;
                    }
                }
                // Otherwise, if they're different file types
                else if (different_types) {
                    bool s_is_dir = s_dir_pop || s_dir_empty;
                    bool t_is_dir = t_dir_pop || t_dir_empty;

                    printf("Source: %s\n", source_path);
                    printf("Target: %s\n", target_path);
                    printf("Have different file types. Deleting target and overwriting source\n\n");

                    // Delete the target. Directories (populated or empty) need directory_delete
                    if (t_is_dir) directory_delete(target_path);
                    else          file_delete(target_path);

                    // Same name on both sides, so target_path is already the destination
                    if (s_is_dir) directory_copy(source_path, target_path);
                    else          file_copy(source_path, target_path);

                    s = s->fts_link;
                    t = t->fts_link;
                }

            // If `string_comparison` < 0, that means the file is in the source, and not the target
            // So, we copy the source to the target and advance only `s`
            // if (string_comparison > 0) {

            // }

            // If `string_comparison` > 0 and they're the same file type, that means the file is in the target, and not the source
            // So, we delete the target file and advance only `t`

        }
            else {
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

    // printf("Arena before reset: ");
    // arena_print_info(arena_scratch);

    arena_scratch->current_offset = 0;

    // printf("Arena after reset: ");
    // arena_print_info(arena_scratch);
    //printf("\n\n");
}
