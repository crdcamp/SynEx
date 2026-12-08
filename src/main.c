#include <dirent.h>
#include <fts.h>
#include <string.h>

#include "../include/arena.h"
#include "../include/sync.h"

int directory_empty(const char *file_path);
bool directory_exists(const char *file_path);
bool pre_handling(const char *source_dir, const char *target_dir);
void post_handling(Arena *arena, char *source_dirs[], size_t source_dirs_size, char *target_dir);

// NOTE: The directory path handling here is a bit more hard coded than I'd like it to be
// however, I'm going to come back to this project another time, since it now works as intended
int main(void) {
    // Create a scratch arena and sync directories
    size_t arena_scratch_buffer_size = PATH_MAX*4;
    Arena arena_scratch = {0};
    _Alignas(DEFAULT_ALIGNMENT) unsigned char arena_scratch_buffer[arena_scratch_buffer_size];
    size_t arena_scratch_buffer_length = sizeof(arena_scratch_buffer) / sizeof(arena_scratch_buffer[0]);
    arena_init(&arena_scratch, arena_scratch_buffer, arena_scratch_buffer_length);

    // Define source and target directories. The arrays must be aligned
    char *source_dirs[] = {"/Users/christiancamp/Desktop", "/Users/christiancamp/Documents"};
    char *target_dirs[] = {"/Volumes/CRCSSD/Desktop", "/Volumes/CRCSSD/Documents"}; // The creation of this target path array will eventually be automated and based on `source_dirs`

    // Prehandling and syncing for individual directories
    size_t source_dirs_size = sizeof(source_dirs) / sizeof(source_dirs[0]);
    size_t target_dirs_size = sizeof(target_dirs) / sizeof(target_dirs[0]);
    if (source_dirs_size != target_dirs_size) {
        printf("Error: An equal number of source and target directories must be provided\nSource directories count: %zu\nTarget directories count: %zu\n", source_dirs_size, target_dirs_size);
        return 1;
    }

    printf("Syncing directories...\n");
    for (size_t i = 0; i < source_dirs_size; i++) {
        if (!pre_handling(source_dirs[i], target_dirs[i])) {
            continue;
        }
        directories_sync(&arena_scratch, source_dirs[i], target_dirs[i]);
    }

    post_handling(&arena_scratch, source_dirs, source_dirs_size, "/Volumes/CRCSSD");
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
    size_t checkpoint = arena->current_offset;
    // Manually Get the file paths for creating a temporary directory in the
    // project folder
    mkdir("tmp", 0777);  // parent must exist; fine if it already does
    for (size_t i = 0; i < source_dirs_size; i++) {
        char *source = source_dirs[i];
        char *slash = strrchr(source, '/');
        char *name = slash ? slash + 1 : source;
        char *path = file_path_concatenate(arena, "tmp", name);
        printf("PATH: %s\n", path);
        if (mkdir(path, 0777) != 0) {
            perror(path);
        }
    }

    // Now we just need to replicate what happens in sync.c to delete
    // unwanted files in the target root directory

    directory_delete("tmp");
    arena->current_offset = checkpoint;
}
