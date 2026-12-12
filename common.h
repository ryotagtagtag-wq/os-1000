#pragma once

typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int uint32_t;
typedef unsigned long uint64_t;
typedef uint32_t size_t;
typedef int bool;
#define true 1
#define false 0
#define NULL 0

#define SYS_PUTCHAR 1
#define SYS_GETCHAR 2
#define SYS_EXIT    3
#define SYS_READFILE  4
#define SYS_WRITEFILE 5

#define va_list  __builtin_va_list
#define va_start __builtin_va_start
#define va_end   __builtin_va_end
#define va_arg   __builtin_va_arg

void printf(const char *fmt, ...);

void *memset(void *buf, char c, size_t n);
void memcpy(void *dest, const void *src, size_t n);
int strcmp(const char *a, const char *b);
void strcpy(char *dest, const char *src);

size_t strlen(const char *s);
int strncmp(const char *a, const char *b, size_t n);
char *strchr(const char *s, int c);
char *strpbrk(const char *s, const char *accept);
char *strtok(char *str, const char *delim);
int atoi(const char *s);
char *itoa(int val, char *buf, int base);
void strcat(char *dest, const char *src);
