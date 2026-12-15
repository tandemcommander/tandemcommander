#include "precomp.h"
#include <stdlib.h>
#include <string.h>
#include "memapi.h"
// feature 480 mutation harness: plain malloc so AddressSanitizer sees every Huffman table
void* MemAlloc(long bytes, void*) { return malloc(bytes); }
int MemFree(void* p, void*) { free(p); return 1; }
void MemCopy(void* d, const void* s, long n) { memcpy(d, s, n); }
void MemZero(void* p, long n) { memset(p, 0, n); }
