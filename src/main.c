#include <dirent.h>

#include "../include/arena.h"
#include "../include/sync.h"

bool directory_empty(char *file_path);
bool directory_exists(char *file_path);
void pre_handling(char *source_directory, char *target_directory);

int main(void) {
    char *source_dir = "/Users/christiancamp/Desktop/Code";
    char *target_dir = "/Volumes/CRCSSD/Code";

    // Check whether the source and target directories exist, and are populated
    if (!directory_exists(source_dir)) {
        printf("Error: Source directory `%s` does not exist\n", source_dir);
        return 1;
    }
    if (directory_empty(source_dir)) {
        printf("Error: An empty source directory was provided. Please provide a populated directory for the source\n");
        return 1;
    }
    if (!directory_exists(target_dir)) {
        printf("Target directory does not exist. Creating target directory for sync.");
        if (mkdir(target_dir, 0777) != 0) {
            perror("Failed to create directory");
            return 1;
        }
    }

    // Create a scratch arena and sync directories
    size_t arena_scratch_buffer_size = PATH_MAX*4;
    Arena arena_scratch = {0};
    _Alignas(DEFAULT_ALIGNMENT) unsigned char arena_scratch_buffer[arena_scratch_buffer_size];
    size_t arena_scratch_buffer_length = sizeof(arena_scratch_buffer) / sizeof(arena_scratch_buffer[0]);
    arena_init(&arena_scratch, arena_scratch_buffer, arena_scratch_buffer_length);

    // Sync the directories
    printf("Syncing directories...\n");
    directories_sync(&arena_scratch, source_dir, target_dir);
    printf("Directories successfully synced\n");

    return 0;
}

bool directory_exists(char *file_path) {
    DIR* dir = opendir("mydir");
    if (dir) {
        /* Directory exists. */
        return true;
        closedir(dir);
    } else if (ENOENT == errno) {
        return false;
        closedir(dir);
    } else {
        printf("`directory_exists` error: %s: %s\n", file_path, strerror(errno));
        exit(EXIT_FAILURE);
        closedir(dir);
    }
}

bool directory_is_empty(const char *file_path) {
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
