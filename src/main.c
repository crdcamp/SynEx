#include "../include/arena.h"
#include "../include/sync.h"

int main(void) {
    // Create a scratch arena
    size_t arena_scratch_buffer_size = PATH_MAX*4;
    Arena arena_scratch = {0};
    _Alignas(DEFAULT_ALIGNMENT) unsigned char arena_scratch_buffer[arena_scratch_buffer_size];
    size_t arena_scratch_buffer_length = sizeof(arena_scratch_buffer) / sizeof(arena_scratch_buffer[0]);
    arena_init(&arena_scratch, arena_scratch_buffer, arena_scratch_buffer_length);

    // Define test directories and test the sync function
    printf("Syncing directories...\n");
    char *source_dir = "/Users/christiancamp/Desktop/Code";
    char *target_dir = "/Volumes/CRCSSD";
    directories_sync(&arena_scratch, source_dir, target_dir);
    // Some actual confirmation of matching directories should precede this
    printf("Directories successfully synced\n");

    return 0;
}
