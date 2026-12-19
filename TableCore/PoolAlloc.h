#pragma once
#include "ChunkHeader.h"
#include <iostream>
#include <new>
#include <cstddef>

template <typename T>
class PoolAlloc {
public:
    PoolAlloc(size_t chunkSize = 4096) {
        this->chunkSize = chunkSize;
        headChunk = nullptr;
        currentChunk = nullptr;
    }

    T* allocate() {
        if (currentChunk == nullptr || currentChunk->freeList == nullptr) {
            findFreeChunk();

            if (currentChunk == nullptr) {
                currentChunk = memAlloc();
            }
        }

        void* temp = currentChunk->freeList;
        currentChunk->freeList = *static_cast<void**>(temp);
        currentChunk->allocCount++;

        return static_cast<T*>(temp);
    }

    void deallocate(T* p) {
        if (!p) return;
        ChunkHeader* targetChunk = findChunk(static_cast<void*>(p));
        if (!targetChunk) return;

        *reinterpret_cast<void**>(p) = targetChunk->freeList;
        targetChunk->freeList = p;
        targetChunk->allocCount--;

        if (targetChunk->allocCount == 0) {
            if (currentChunk == targetChunk) {
                currentChunk = nullptr;
            }

            if (headChunk == targetChunk) {
                headChunk = targetChunk->nextChunk;
                if (headChunk != nullptr) {
                    headChunk->prevChunk = nullptr;
                }
            }
            else {
                ChunkHeader* prev = targetChunk->prevChunk;
                prev->nextChunk = targetChunk->nextChunk;
                if (targetChunk->nextChunk != nullptr) {
                    targetChunk->nextChunk->prevChunk = prev;
                }
            }
            delete[] reinterpret_cast<char*>(targetChunk);
        }
        else if (currentChunk == nullptr || currentChunk->freeList == nullptr) {
            currentChunk = targetChunk;
        }
    }

    ~PoolAlloc() {
        ChunkHeader* current = headChunk;
        while (current != nullptr) {
            ChunkHeader* next = current->nextChunk;
            delete[] reinterpret_cast<char*>(current);
            current = next;
        }
    }

private:
    ChunkHeader* memAlloc() {
        char* rawChunk = new char[sizeof(ChunkHeader) + bytesT * chunkSize];
        ChunkHeader* newChunk = new (rawChunk) ChunkHeader();

        if (headChunk != nullptr) {
            headChunk->prevChunk = newChunk;
        }
        newChunk->nextChunk = headChunk;
        headChunk = newChunk;

        dividing(newChunk);
        return newChunk;
    }

    void dividing(ChunkHeader* curChunk) {
        char* buffer = reinterpret_cast<char*>(curChunk) + sizeof(ChunkHeader);
        void* slot;
        for (size_t i = 0; i < chunkSize; ++i) {
            slot = buffer + i * bytesT;
            *static_cast<void**>(slot) = buffer + (i + 1) * bytesT;
        }
        slot = buffer + (chunkSize - 1) * bytesT;
        *static_cast<void**>(slot) = nullptr;

        curChunk->freeList = buffer;
    }

    ChunkHeader* findChunk(void* p) {
        char* target = static_cast<char*>(p);
        ChunkHeader* current = headChunk;

        while (current != nullptr) {
            char* startOfSlot = reinterpret_cast<char*>(current) + sizeof(ChunkHeader);
            char* endOfSlot = startOfSlot + chunkSize * bytesT;
            if (target >= startOfSlot && target < endOfSlot) return current;
            current = current->nextChunk;
        }
        return nullptr;
    }

    void findFreeChunk() {
        ChunkHeader* temp = headChunk;
        currentChunk = nullptr;
        while (temp != nullptr) {
            if (temp->freeList != nullptr) {
                currentChunk = temp;
                return;
            }
            temp = temp->nextChunk;
        }
    }

    ChunkHeader* headChunk;
    ChunkHeader* currentChunk;
    const size_t bytesT = sizeof(T);
    size_t chunkSize;
};