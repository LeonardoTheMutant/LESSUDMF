#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "strings.h"
#include "block.h"

block_t* blocks = 0;
uint32_t blockCount = 0;

// Get the value for a key in a block
const char* getFieldValueFromBlock(const block_t* blk, const char* key)
{
    if (!(blk && key))
        return 0;

    for (uint8_t i = 0; i < blk->fieldsCount; i++) {
        if (!strcmp(blk->fields[i].key, key))
            return blk->fields[i].value;
    }
    return 0;
}

long getIntValueFromBlock(const block_t* blk, const char* key)
{
    if (!(blk && key))
        return 0;

    for (uint8_t i = 0; i < blk->fieldsCount; i++) {
        if (!strcmp(blk->fields[i].key, key))
            return strtol(blk->fields[i].value, 0, 10);
    }
    return 0;
}


// Check if the block contains a field with the given key
uint8_t BOOL_BlockHasField(const block_t* blk, const char* strkey)
{
    if (!(blk && strkey))
        return 0;

    for (uint8_t i = 0; i < blk->fieldsCount; i++) {
        if (!strcmp(blk->fields[i].key, strkey))
            return 1;
    }
    return 0;
}

// Check if string is a valid float number
uint8_t BOOL_IsStrFloat(const char* s)
{
    if (s) {
        float num;
        char extra;

        // Attempt to parse the string as a float and detect any extra characters
        if (sscanf(s, " %f %c", &num, &extra) == 1)
            return 1;
    }
    return 0;
}

// Add a key/value field into block
void BLOCK_AddField(block_t* blk, const char* key, const char* value)
{
    if (!(blk && key))
        return;

    field_t* tmp = (field_t*)realloc(blk->fields, (blk->fieldsCount + 1) * sizeof(field_t));
    if (!tmp) {
        fprintf(stderr, "%s %s re%s the new field in block\n", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR);
        exit(1);
    }
    blk->fields = tmp;

    const char* val = value ? value : "0";
    size_t keySize = strlen(key) + 1;
    size_t valSize = strlen(val) + 1;
    blk->fields[blk->fieldsCount].key = (char*)malloc(keySize);
    blk->fields[blk->fieldsCount].value = (char*)malloc(valSize);
    if (!blk->fields[blk->fieldsCount].key || !blk->fields[blk->fieldsCount].value) {
        fprintf(stderr, "%s addField: out of memory while copying strings\n", ERROR_STR);
        exit(1);
    }
    memcpy(blk->fields[blk->fieldsCount].key, key, keySize);
    memcpy(blk->fields[blk->fieldsCount].value, val, valSize);

    blk->fieldsCount++;
}

//Remove key/value field from block (by key)
void BLOCK_RemoveField(block_t* blk, const char* key)
{
    if (!(blk && key))
        return;

    for (uint8_t i = 0; i < blk->fieldsCount; i++) {
        if (!strcmp(blk->fields[i].key, key)) {
            free(blk->fields[i].key);
            // blk->fields[i].key = 0;
            free(blk->fields[i].value);
            // blk->fields[i].value = 0;
            memmove(&blk->fields[i], &blk->fields[i + 1], (blk->fieldsCount - i - 1) * sizeof(field_t));
            // for (uint8_t j = i; j < blk->fieldsCount - 1; j++) blk->fields[j] = blk->fields[j + 1];
            blk->fieldsCount--;

            if (blk->fieldsCount) {
                blk->fields = (field_t*)realloc(blk->fields, blk->fieldsCount * sizeof(field_t));
                if (!blk->fields) {
                    fprintf(stderr, "%s %s re%s the reduced fields array in block\n", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR);
                    exit(1);
                }
            } else {
                free(blk->fields);
                blk->fields = 0;
            }
            return;
        }
    }
}

// Overwrite the value of an existing field (or add it if missing)
void BLOCK_SetField(block_t* blk, const char* key, const char* value)
{
    for (uint8_t i = 0; i < blk->fieldsCount; i++) {
        if (!strcmp(blk->fields[i].key, key)) {
            size_t size = strlen(value) + 1;
            char* tmp = (char*)realloc(blk->fields[i].value, size);
            if (!tmp) {
                fprintf(stderr, "%s %s %s field value\n", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR);
                exit(1);
            }
            memcpy(tmp, value, size);
            blk->fields[i].value = tmp;
            return;
        }
    }
    BLOCK_AddField(blk, key, value);
}

// Compare two block_t structs
char BOOL_AreBlocksEqual(const block_t* a, const block_t* b)
{
    if (!(a && b))
        return 0;

    if (a->fieldsCount != b->fieldsCount)
        return 0;
    char* matched = (char*)calloc(a->fieldsCount, 1);
    if (!matched)
        return 0;

    for (uint8_t i = 0; i < a->fieldsCount; i++) {
        int found = 0;
        for (uint8_t j = 0; j < b->fieldsCount; j++) {
            if (!matched[j] && !strcmp(a->fields[i].key, b->fields[j].key) && !strcmp(a->fields[i].value, b->fields[j].value)) {
                matched[j] = 1;
                found = 1;
                break;
            }
        }
        if (!found) {
            free(matched);
            return 0;
        }
    }
    free(matched);
    return 1;
}

// FNV-1a over a NUL-terminated string, continuing from an existing hash
static uint32_t hashString(const char* str, uint32_t hash)
{
    for (; *str; str++) {
        hash ^= (uint8_t)*str;
        hash *= 16777619u;
    }
    return hash;
}

// Final avalanche mix so similar field hashes spread across hash table buckets
static uint32_t hashMix(uint32_t h)
{
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    return h ^ (h >> 16);
}

// Numeric, order-independent hash of a block's fields.
// Hashes the same data that BOOL_AreBlocksEqual() compares (fields only, no header),
// so equal blocks always produce the same hash regardless of field order.
uint32_t hashBlock(const block_t* blk)
{
    if (!blk)
        return 0;

    uint32_t sum = 0;
    for (uint8_t i = 0; i < blk->fieldsCount; i++) {
        uint32_t h = hashString(blk->fields[i].key, 2166136261u);
        h = hashString("=", h); // separate key from value
        h = hashString(blk->fields[i].value, h);
        sum += hashMix(h); // addition is commutative -> order-independent
    }
    return hashMix(sum ^ ((uint32_t)blk->fieldsCount * 0x9e3779b9u));
}
