#include <dirent.h>
#include <fts.h>
#include <string.h>

#include "../include/arena.h"
#include "../include/sync.h"

bool directory_exists(const char *file_path);
int directory_empty(const char *file_path);
bool pre_handling(const char *source_dir, const char *target_dir);
void post_handling(Arena *arena, char *source_dirs[], size_t source_dirs_size, char *target_dir);

// NOTE: The directory path handling here is a bit more hard coded than I'd like it to be
// however, I'm going to come back to this project another time, since it now works as intended
int main(void) {
    // Create a scratch arena and sync directories
    size_t arena_scratch_buffer_size = PATH_MAX*4;
    Arena arena = {0};
    _Alignas(DEFAULT_ALIGNMENT) unsigned char arena_scratch_buffer[arena_scratch_buffer_size];
    size_t arena_scratch_buffer_length = sizeof(arena_scratch_buffer) / sizeof(arena_scratch_buffer[0]);
    arena_init(&arena, arena_scratch_buffer, arena_scratch_buffer_length);

    // Define source and target directories. The arrays must be aligned
    char *source_dirs[] = {"/Users/christiancamp/Desktop", "/Users/christiancamp/Documents"};
    // Will convert this to a base path that's based on `source_dirs`. No need for this to be an array
    char *target_dirs[] = {"/Volumes/CRCSSD/Desktop", "/Volumes/CRCSSD/Documents"};

    // Prehandling and syncing for individual directories
    size_t source_dirs_size = sizeof(source_dirs) / sizeof(source_dirs[0]);
    size_t target_dirs_size = sizeof(target_dirs) / sizeof(target_dirs[0]);

    // Temporary error handling for the currently sh***y data structures
    // I'm temporarily using here. Won't be neccesarry when `source_dirs` is
    // acting as a base path for `target_dirs`
    if (source_dirs_size != target_dirs_size) {
        return 1;
    }

    printf("Syncing directories...\n");
    for (size_t i = 0; i < source_dirs_size; i++) {
        if (!pre_handling(source_dirs[i], target_dirs[i])) {
            continue;
        }
        directories_sync(&arena, source_dirs[i], target_dirs[i]);
    }
    post_handling(&arena, source_dirs, source_dirs_size, "/Volumes/CRCSSD");
    printf("Directories successfully synced\n");

    return 0;
}

bool directory_exists(const char *file_path) {
    struct stat st;
    if (stat(file_path, &st) == 0) {
        return S_ISDIR(st.st_mode);
    }
    if (errno == ENOENT || errno == ENOTDIR) {
        return false;
    }
    fprintf(stderr, "`directory_exists` error: %s: %s\n", file_path, strerror(errno));
    exit(EXIT_FAILURE);
}

// 1 = empty, 0 = not empty, -1 = error
int directory_empty(const char *file_path) {
    DIR *directory = opendir(file_path);
    if (directory == NULL) {
        fprintf(stderr, "%s: %s\n", file_path, strerror(errno));
        return -1;
    }
    int result = 1;
    struct dirent *entry;
    while ((entry = readdir(directory)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        result = 0;
        break;
    }
    closedir(directory);
    return result;
}

// Returns true only if the pair is safe to sync
bool pre_handling(const char *source_dir, const char *target_dir) {
    if (!directory_exists(source_dir)) {
        fprintf(stderr, "Error: Source directory `%s` does not exist\n", source_dir);
        return false;
    }
    if (directory_empty(source_dir) != 0) {  // empty OR error
        fprintf(stderr, "Error: Source `%s` is empty or unreadable\n", source_dir);
        return false;
    }
    if (!directory_exists(target_dir)) {
        if (mkdir(target_dir, 0777) != 0 && errno != EEXIST) {
            fprintf(stderr, "Failed to create `%s`: %s\n", target_dir, strerror(errno));
            return false;
        }
    }
    return true;
}


// Create a dummy directory that's just a copy of the file names and the target directory root structure
// This will be `dummy_dir`

// Using the `dummy_dir`, create a function called `post_handling` that compares
// the root children of the dummy directory with the root children of the source directory
// and delete non-matching files
// Don't forget to close files and delete the dummy directory as well

// Clean up the root of the target directory
void post_handling(Arena *arena, char *source_dirs[], size_t source_dirs_size, char *target_dir) {
    printf("\n\n");
    const size_t arena_mark = arena->current_offset;
    char *tmp = "tmp";
    mkdir(tmp, 0777);
    for (size_t i = 0; i < source_dirs_size; i++) {
        char *source = source_dirs[i];
        char *slash = strrchr(source, '/');
        char *name = slash ? slash + 1 : source;
        char *path = file_path_concatenate(arena, tmp, name);
        printf("TMP PATH: %s\n", path);
        if (mkdir(path, 0777) != 0) {
            perror(path);
        }
    }

    // Create a list of the source root files
    char *tmp_fts[] = {tmp, NULL};
    FTS *tmp_handle = fts_open(tmp_fts, FTS_PHYSICAL, by_name);
    FTSENT *tmp_dir_children = children_get_list(tmp_handle);
    printf("\nTMP CHILDREN:\n");
    FTSENT *s = tmp_dir_children;
    while (s != NULL) {
        printf("%s\n", s->fts_name);
        s = s->fts_link;
    }

    // Create a list of the target root files
    char *target_root_fts[] = {target_dir, NULL};
    FTS *target_root_handle = fts_open(target_root_fts, FTS_PHYSICAL, by_name);
    FTSENT *target_root_children = children_get_list(target_root_handle);
    printf("\nTARGET ROOT CHILDREN:\n");
    FTSENT *t = target_root_children;
    while (t != NULL) {
        t = files_skip(t);
        printf("%s\n", t->fts_name);
        t = t->fts_link;
    }


    // Mimic the file deletion/creation found in `sync.c` to
    // delete files from `t` that are not found in `s`
    while (s != NULL || t != NULL) {
        arena->current_offset = arena_mark;
        t = files_skip(t);

        if (t == NULL) {
            while (s != NULL) {
                arena->current_offset = arena_mark;
                s = files_skip(s);
                if (s == NULL) break;

                int s_type = file_type(s);
                char *source_path_copy = file_path_concatenate(arena, s->fts_path, s->fts_name);
                char *target_path_copy = file_path_concatenate(arena, target_dir, s->fts_name);

                // If it's a populated directory
                if (s_type == 1) {
                    // printf("Source copy path:    %s\n", source_path_copy);
                    // printf("Target copy path:    %s\n\n", target_path_copy);
                    directory_copy(source_path_copy, target_path_copy);
                }
                // If it's a file, symlink, or empty directory
                else if ((s_type == 2) || (s_type == 3)) {
                    // printf("Copying source file: %s\n", source_path_copy);
                    // printf("Into target file:    %s\n\n", target_path_copy);
                    file_copy(source_path_copy, target_path_copy);
                }
                else file_unhandled_type(s, t);

                s = s->fts_link;
            }
        }

        if (s == NULL) {
            while (t != NULL) {
                arena->current_offset = arena_mark;
                t = files_skip(t);
                if (t == NULL) break;

                int t_type = file_type(t);
                char *target_path_delete = file_path_concatenate(arena, t->fts_path, t->fts_name);

                // If it's a populated directory
                if (t_type == 1) {
                    // printf("Deleting target directory: %s\n\n", target_path_delete);
                    directory_delete(target_path_delete);
                }
                // If it's a file, symlink, or empty directory
                else if ((t_type == 2) || (t_type == 3)) {
                    // printf("Deleting target file: %s\n\n", target_path_delete);
                    file_delete(target_path_delete);
                }
                else file_unhandled_type(s, t);

                t = t->fts_link;
            }
        }
    }


    //directory_delete("tmp");
    fts_close(tmp_handle);
    fts_close(target_root_handle);
    arena->current_offset = checkpoint;
    printf("\n\n");
}
