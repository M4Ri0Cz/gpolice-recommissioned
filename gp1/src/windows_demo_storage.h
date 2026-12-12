#ifndef GP_WINDOWS_DEMO_STORAGE_H
#define GP_WINDOWS_DEMO_STORAGE_H
#ifdef _WIN32
#include <stddef.h>
#include <stdio.h>
#include <time.h>
typedef int (*GPDemoDirectoryVisit)(const char *utf8_name,void *context);
int gp_demo_storage_mkdir(const char *utf8_path);
int gp_demo_storage_enumerate(const char *utf8_path,GPDemoDirectoryVisit visit,void *context);
FILE *gp_demo_storage_fopen(const char *utf8_path,const char *mode);
FILE *gp_demo_storage_open_exclusive(const char *utf8_path,const char *mode,int delete_on_close);
/* Unique, exclusively created binary update stream in this private directory.
 * The CRT owns deletion when the last journal handle closes. */
FILE *gp_demo_storage_open_journal(const char *utf8_directory);
int gp_demo_storage_unlink(const char *utf8_path);
int gp_demo_storage_flush(FILE *file);
int gp_demo_storage_truncate(FILE *file,unsigned long long length);
int gp_demo_storage_publish(const char *utf8_source,const char *utf8_target);
int gp_demo_storage_localtime(time_t value,struct tm *out);
#endif
#endif
