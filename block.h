#include <stdint.h>

#ifndef __BLOCK_H__
#define __BLOCK_H__

// Key/Value pair inside data block
typedef struct {
    char* key;
    char* value;
} field_t;

// single TEXTMAP data block
typedef struct {
    char header[8]; //"sector", "sidedef", "thing", etc.
    uint8_t fieldsCount; // amount of fields the block has
    field_t* fields; // array of key/value fields
} block_t;

extern block_t* blocks;
extern uint32_t blockCount;

const char* getFieldValueFromBlock(const block_t* blk, const char* key);
long getIntValueFromBlock(const block_t* blk, const char* key);
uint8_t BOOL_BlockHasField(const block_t* blk, const char* strkey);
uint8_t BOOL_IsStrFloat(const char* s);
char BOOL_AreBlocksEqual(const block_t* a, const block_t* b);
void BLOCK_AddField(block_t* blk, const char* key, const char* value);
void BLOCK_RemoveField(block_t* blk, const char* key);
void BLOCK_SetField(block_t* blk, const char* key, const char* value);
uint32_t hashBlock(const block_t* blk);

#endif
