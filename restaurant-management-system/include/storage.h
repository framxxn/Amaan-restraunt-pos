/* storage.h - file persistence with safe replacement and corruption recovery */
#ifndef STORAGE_H
#define STORAGE_H
#include <stddef.h>

extern char g_data_dir[128];
extern int  g_storage_quiet;       /* 1 = do not print warnings */

void storage_path(const char *name, char *buf, size_t cap);
int  storage_load_all(void);                  /* number of warnings */
int  storage_save_all(void);                  /* 0 = success */
int  storage_switch_dir(const char *dir);
#endif
