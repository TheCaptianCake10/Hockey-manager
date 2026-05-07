#include "save.h"
#include <stdio.h>
#include <string.h>
#include <dirent.h>

#define SAVE_MAGIC   0x484F434B  /* "HOCK" */
#define SAVE_VERSION 1

typedef struct { unsigned int magic; int version; } SaveHeader;

int save_game(const GameState *gs, const char *filename) {
    char path[256];
    snprintf(path, sizeof(path), "saves/%s.sav", filename);
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "Cannot open save file: %s\n", path); return 0; }
    SaveHeader hdr = { SAVE_MAGIC, SAVE_VERSION };
    fwrite(&hdr, sizeof(hdr), 1, f);
    fwrite(gs, sizeof(GameState), 1, f);
    fclose(f);
    printf("\033[32m  Game saved to '%s'.\033[0m\n", path);
    return 1;
}

int load_game(GameState *gs, const char *filename) {
    char path[256];
    snprintf(path, sizeof(path), "saves/%s.sav", filename);
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "Cannot open save file: %s\n", path); return 0; }
    SaveHeader hdr;
    if (fread(&hdr, sizeof(hdr), 1, f) != 1) { fclose(f); return 0; }
    if (hdr.magic != SAVE_MAGIC || hdr.version != SAVE_VERSION) {
        fprintf(stderr, "Invalid or incompatible save file.\n");
        fclose(f);
        return 0;
    }
    if (fread(gs, sizeof(GameState), 1, f) != 1) { fclose(f); return 0; }
    fclose(f);
    printf("\033[32m  Game loaded from '%s'.\033[0m\n", path);
    return 1;
}

void save_list_files(void) {
    DIR *d = opendir("saves");
    if (!d) { printf("  No saves found.\n"); return; }
    struct dirent *e;
    int found = 0;
    while ((e = readdir(d)) != NULL) {
        if (strstr(e->d_name, ".sav")) {
            char name[64];
            strncpy(name, e->d_name, sizeof(name)-1);
            char *dot = strstr(name, ".sav");
            if (dot) *dot = '\0';
            printf("  - %s\n", name);
            found++;
        }
    }
    closedir(d);
    if (!found) printf("  No saves found.\n");
}
