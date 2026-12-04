/*
 * host/main.c - Linux host runner for Outlast Clean-Room Lazy JIT.
 *
 * Usage: outlast-host <outlast_game_dir> [user_dir] [extra_game_args...]
 */
#define _GNU_SOURCE
#include "ol.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <outlast_dir> [user_dir] [args...]\n", argv[0]);
        return 1;
    }
    snprintf(ol_gamedir, sizeof ol_gamedir, "%s", argv[1]);
    if (argc >= 3 && argv[2][0] != '-') {
        snprintf(ol_userdir, sizeof ol_userdir, "%s", argv[2]);
    } else {
        snprintf(ol_userdir, sizeof ol_userdir, "%s", "/tmp/outlast-user");
    }
    mkdir(ol_userdir, 0777);
    if (getenv("OL_TRACE")) ol_trace = atoi(getenv("OL_TRACE"));

    /* Change working directory to Binaries/Linux so relative UE3 paths work identically to native Linux */
    char bindir[1200], elf_path[1280];
    snprintf(bindir, sizeof bindir, "%s/Binaries/Linux", ol_gamedir);
    snprintf(elf_path, sizeof elf_path, "%s/OLGame.x86_64", bindir);
    if (chdir(bindir) != 0) {
        ol_log("[host] warning: chdir(%s) failed", bindir);
    }

    ol_register_libc();
    ol_register_media();
    ol_register_sdl2();
    ol_register_gl();

    if (ol_load_elf(elf_path) != 0) {
        ol_log("[host] failed to load %s", elf_path);
        return 2;
    }

    char *g_argv[32];
    int g_argc = 0;
    g_argv[g_argc++] = elf_path;
    int start_extra = (argc >= 3 && argv[2][0] != '-') ? 3 : 2;
    for (int i = start_extra; i < argc && g_argc < 30; i++) {
        g_argv[g_argc++] = argv[i];
    }
    g_argv[g_argc] = NULL;

    return ol_run(g_argc, g_argv);
}
