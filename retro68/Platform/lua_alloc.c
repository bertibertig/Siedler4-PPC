/* S4 PPC: the allocator of the Lua 3.2.1 interpreter (the map scripts).
 * Retro68's malloc is one NewPtr per block, and a script start makes
 * some 15000 small blocks (the game's constant tables): 1.1 s on the
 * PowerBook G3. Lua's sources stay unmodified: CMakeLists.txt and
 * host_run.sh compile them with malloc/realloc/free renamed to these.
 *
 * Blocks up to 256 bytes come from free lists per 8-byte size class,
 * carved from 64 KB chunks that are kept for the next script; larger
 * ones go to malloc. Every block has an 8-byte header (its class, 0:
 * malloc), so the user part stays 8-byte aligned for doubles. */
#include <stdlib.h>
#include <string.h>

#define CLASSES 32           /* 8 .. 256 bytes */
#define HEADER 8
#define CHUNK 0x10000

typedef union Block {
    union Block *next;       /* while free */
    double align;
} Block;

static Block *gFree[CLASSES + 1];
static unsigned char *gChunk;
static size_t gChunkLeft;

static void *FromChunk(size_t size)
{
    void *block;

    if (gChunkLeft < size) {
        gChunk = (unsigned char *)malloc(CHUNK);
        if (gChunk == NULL) {
            gChunkLeft = 0;
            return NULL;
        }
        gChunkLeft = CHUNK;
    }
    block = gChunk;
    gChunk += size;
    gChunkLeft -= size;
    return block;
}

void *S4LuaMalloc(size_t size)
{
    size_t kind = (size + 7) / 8;
    unsigned char *block;

    if (size == 0)
        kind = 1;
    if (kind > CLASSES) {
        block = (unsigned char *)malloc(size + HEADER);
        kind = 0;
    } else if (gFree[kind] != NULL) {
        block = (unsigned char *)gFree[kind];
        gFree[kind] = gFree[kind]->next;
    } else {
        block = (unsigned char *)FromChunk(kind * 8 + HEADER);
    }
    if (block == NULL)
        return NULL;
    *(size_t *)block = kind;
    return block + HEADER;
}

void S4LuaFree(void *pointer)
{
    unsigned char *block;
    size_t kind;

    if (pointer == NULL)
        return;
    block = (unsigned char *)pointer - HEADER;
    kind = *(size_t *)block;
    if (kind == 0) {
        free(block);
        return;
    }
    ((Block *)block)->next = gFree[kind];
    gFree[kind] = (Block *)block;
}

void *S4LuaRealloc(void *pointer, size_t size)
{
    size_t kind, old;
    void *moved;

    if (pointer == NULL)
        return S4LuaMalloc(size);
    kind = *(size_t *)((unsigned char *)pointer - HEADER);
    if (kind == 0) {
        unsigned char *block = (unsigned char *)realloc((unsigned char *)pointer - HEADER, size + HEADER);

        return block != NULL ? block + HEADER : NULL;
    }
    old = kind * 8;
    if (size <= old && size + 8 > old)
        return pointer;
    moved = S4LuaMalloc(size);
    if (moved != NULL) {
        memcpy(moved, pointer, size < old ? size : old);
        S4LuaFree(pointer);
    }
    return moved;
}
