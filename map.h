#ifndef __MAP_H__
#define __MAP_H__

#include "block.h"
#include <stdint.h>

enum slopeType {
    SLOPE_NONE,
    SLOPE_SECTOR,
    SLOPE_LINE,
    SLOPE_VERTEX
};

typedef struct {
    block_t* block;
    enum slopeType slope;
} sector_t;

typedef struct {
    block_t* block;
    sector_t* sector;
} sidedef_t;

typedef struct {
	block_t* block;
} vertex_t;

typedef struct {
    block_t* block;
    vertex_t* v1;
    vertex_t* v2;
    sidedef_t* sidefront;
    sidedef_t* sideback;
} linedef_t;

extern vertex_t* verticies;
extern uint32_t vertexCount;
extern sector_t* sectors;
extern uint32_t sectorCount;
extern sidedef_t* sidedefs;
extern uint32_t sidedefCount;
extern linedef_t* linedefs;
extern uint32_t linedefCount;

void MAP_RemoveSpecialLineTextures();
void MAP_RemoveUnseenSideTextures();
void MAP_MergeSectors();
void MAP_MergeSidedefs();
void MAP_RemoveAngleFromThings();
void MAP_RemoveFieldsWithDefaults(void);
void MAP_RemoveUnseenFlatTextures(void);
void TEXTMAP_Parse(char* textmapdata);
void TEXTMAP_BuildReferences(void);
char* TEXTMAP_Generate(void);

#endif
