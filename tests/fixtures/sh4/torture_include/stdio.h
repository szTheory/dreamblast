#ifndef DREAMBLAST_TORTURE_STDIO_H
#define DREAMBLAST_TORTURE_STDIO_H
#include <stddef.h>
#include <stdarg.h>
typedef struct db_torture_file FILE;
extern FILE *stdin;
extern FILE *stdout;
extern FILE *stderr;
#define EOF (-1)
int printf(const char *format, ...);
int fprintf(FILE *stream, const char *format, ...);
int sprintf(char *buffer, const char *format, ...);
int snprintf(char *buffer, size_t size, const char *format, ...);
int vprintf(const char *format, va_list arguments);
int vfprintf(FILE *stream, const char *format, va_list arguments);
int vsprintf(char *buffer, const char *format, va_list arguments);
int vsnprintf(char *buffer, size_t size, const char *format, va_list arguments);
int puts(const char *text);
int putchar(int value);
int getchar(void);
FILE *fopen(const char *path, const char *mode);
int fclose(FILE *stream);
int fputs(const char *text, FILE *stream);
size_t fread(void *buffer, size_t size, size_t count, FILE *stream);
size_t fwrite(const void *buffer, size_t size, size_t count, FILE *stream);
#endif
