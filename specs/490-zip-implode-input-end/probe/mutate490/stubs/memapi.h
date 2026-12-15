#pragma once
// feature 480 mutation harness: replaces the plug-in's memapi.h (plain functions, see memapi_stub.cpp)
void* MemAlloc(long bytes, void* heapInfo);
int MemFree(void* pointer, void* heapInfo);
void MemCopy(void* destination, const void* source, long length);
void MemZero(void* pointer, long length);
#ifndef NULL
#define NULL 0
#endif
