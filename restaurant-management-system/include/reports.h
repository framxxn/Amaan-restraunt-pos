/* reports.h - TXT and CSV report generation into reports/ */
#ifndef REPORTS_H
#define REPORTS_H
#include <stdio.h>
#include "types.h"

#define REPORT_COUNT 10
extern char g_report_dir[128];
extern const char *report_names[REPORT_COUNT];

/* Writes report #index (0-based). arg is a customer id for report 5, otherwise ignored.
   Returns OK and the created path in path. */
Err  report_generate(int index, int csv, int arg, char *path, size_t cap);
void reports_ui(void);
#endif
