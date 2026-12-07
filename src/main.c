#include <cstdlib>
#include <dirent.h>

#include "../include/arena.h"
#include "../include/sync.h"

bool directory_empty(const char *file_path);
bool directory_exists(const char *file_path);
void pre_handling(char *source_directory, char *target_directory);

int main(void) {
    // Create a scratch arena and sync directories
    size_t arena_scratch_buffer_size = PATH_MAX*4;
    Arena arena_scratch = {0};
    _Alignas(DEFAULT_ALIGNMENT) unsigned char arena_scratch_buffer[arena_scratch_buffer_size];
    size_t arena_scratch_buffer_length = sizeof(arena_scratch_buffer) / sizeof(arena_scratch_buffer[0]);
    arena_init(&arena_scratch, arena_scratch_buffer, arena_scratch_buffer_length);

    char *source_dirs[] = {"/Users/christiancamp/Desktop/Code", "/Users/christiancamp/Documents"};
    char *target_dirs[] = {"/Volumes/CRCSSD/Code", "/Volumes/CRCSSD/Code"};

    size_t source_dirs_size = sizeof(source_dirs) / sizeof(source_dirs[0]);
    size_t target_dirs_size = sizeof(target_dirs) / sizeof(target_dirs[0]);
    if (source_dirs_size != target_dirs_size) {
        printf("Error: An equal number of source and target directories must be provided\nSource directories count: %zu\nTarget directories count: %zu\n", source_dirs_size, target_dirs_size);
        return 1;
    }
    for (size_t i = 0; i < source_dirs_size; i++) {
        pre_handling(source_dirs[i], target_dirs[i]);
        directories_sync(&arena_scratch, source_dirs[i], target_dirs[i]);
    }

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

bool directory_empty(const char *file_path) {
    DIR *directory = opendir(file_path);
    if (directory == NULL) {
        fprintf(stderr, "%s: %s\n", file_path, strerror(errno));
        return false;
    }
    bool is_empty = true;
    struct dirent *entry;

    while ((entry = readdir(directory)) != NULL) {
        bool is_current_dir = (strcmp(entry->d_name, ".") == 0);
        bool is_parent_dir  = (strcmp(entry->d_name, "..") == 0);

        if (is_current_dir || is_parent_dir) {
            continue;
        }

        is_empty = false;
        break;
    }

    closedir(directory);
    return is_empty;
}

void pre_handling(char *source_dir, char *target_dir) {
// Check whether the source and target directories exist, and are populated
    if (!directory_exists(source_dir)) {
        printf("Error: Source directory `%s` does not exist\n", source_dir);
        return;
    }
    if (directory_empty(source_dir)) {
        printf("Error: An empty source directory was provided. Please provide a populated source directory\n");
        return;
    }
    if (!directory_exists(target_dir)) {
        printf("Target directory `%s' does not exist. Creating...\n", target_dir);
        if (mkdir(target_dir, 0777) != 0) {
            perror("Failed to create directory");
            exit(EXIT_FAILURE);
            return;
        }
    }
}
