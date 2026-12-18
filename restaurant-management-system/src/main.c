/* main.c - program entry: command-line options, login loop, clean shutdown */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <unistd.h>
#endif
#include "app.h"
#include "auth.h"
#include "dashboard.h"
#include "demo.h"
#include "storage.h"
#include "ui.h"
#include "validation.h"

static void on_eof(void) { storage_save_all(); }

static void usage(const char *prog)
{
    printf("Usage: %s [options]\n"
           "  --plain            no colours, ASCII only\n"
           "  --color            force colours\n"
           "  --demo             start with the fictional demo data (folder %s)\n"
           "  --data DIR         use DIR for the data files\n"
           "  --run-scenarios    run demo scenarios A-G and exit\n"
           "  --help             this text\n", prog, DEMO_DIR);
}

int main(int argc, char **argv)
{
    int demo = 0, scenarios = 0, force_color = 0;
#ifdef _WIN32
    g_plain = 1;
#else
    const char *term = getenv("TERM");
    g_plain = !isatty(1) || getenv("NO_COLOR") != NULL || (term && strcmp(term, "dumb") == 0);
#endif
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--plain") == 0) g_plain = 1;
        else if (strcmp(argv[i], "--color") == 0) force_color = 1;
        else if (strcmp(argv[i], "--demo") == 0) demo = 1;
        else if (strcmp(argv[i], "--run-scenarios") == 0) scenarios = demo = 1;
        else if (strcmp(argv[i], "--data") == 0 && i + 1 < argc) str_copy(g_data_dir, sizeof g_data_dir, argv[++i]);
        else { usage(argv[0]); return strcmp(argv[i], "--help") == 0 ? 0 : 1; }
    }
    if (force_color) g_plain = 0;
    if (demo) str_copy(g_data_dir, sizeof g_data_dir, DEMO_DIR);

    app_init();
    g_eof_hook = on_eof;
    make_dir(g_data_dir);
    storage_load_all();

    if (scenarios) {
        demo_reset();
        demo_run_all();
        app_free();
        return 0;
    }
    if (demo && app.menu.n == 0) demo_reset();

    while (auth_login_screen()) {
        dashboard_run();
        auth_logout();
        storage_save_all();
        printf("\nLogged out.\n");
    }
    storage_save_all();
    app_free();
    printf("Goodbye.\n");
    return 0;
}
