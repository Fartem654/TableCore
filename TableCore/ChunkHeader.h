#pragma once
#include <cstddef>

struct ChunkHeader {
    ChunkHeader* nextChunk = nullptr;
    ChunkHeader* prevChunk = nullptr;
    void* freeList = nullptr;
    size_t allocCount = 0;
};