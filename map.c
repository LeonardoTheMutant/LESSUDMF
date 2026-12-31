#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "strings.h"
#include "lessudmf.h"
#include "config.h"
#include "block.h"
#include "map.h"

vertex_t* verticies = 0;
uint32_t vertexCount = 0;
linedef_t* linedefs = 0;
uint32_t linedefCount = 0;
sidedef_t* sidedefs = 0;
uint32_t sidedefCount = 0;
sector_t* sectors = 0;
uint32_t sectorCount = 0;

enum slopeType getSectorSlopeType(const sector_t* sector)
{
    // Check for slope definitions in the sector itself
    for (uint8_t i = 0; config.sectorFieldsSlope[i]; i++) {
        if (getFieldValueFromBlock(sector->block, config.sectorFieldsSlope[i]))
            return SLOPE_SECTOR;
    }

    // Check for linedefs that make slopes
    for (uint32_t l = 0; l < linedefCount; l++) {
        linedef_t *line = &linedefs[l];
        block_t* blk = line->block;
        sidedef_t* sidefront = line->sidefront;
        sidedef_t* sideback = line->sideback;
        uint16_t special = (uint16_t)getIntValueFromBlock(blk, SPECIAL_STR);
        if (special) {
            for (uint8_t i = 0; config.linedefSpecialsSlope[i]; i++) {
                if (special == config.linedefSpecialsSlope[i]) {

                    // Alright, I am gonna cheat here a little and hardcode a special case for SRB2
                    if ((gameEngine == ENGINE_SRB2) && (special == 700) && sidefront && sideback) { // Line Special 700: "Create sector-based slope"
                        uint8_t arg0 = getIntValueFromBlock(blk, "arg0"); // line side for floor slope
                        uint8_t arg1 = getIntValueFromBlock(blk, "arg1"); // line side for ceil slope
                        if (getIntValueFromBlock(blk, "arg2") & 4) // flags (we're interested in flag 4 - "copy to other side")
                            return 1;

                        switch(arg0) { // Floor
                            case 1: // Front
                                if (sidefront->sector == sector)
                                    return SLOPE_LINE;
                                break;
                            case 2: // Back
                                if (sideback->sector == sector)
                                    return SLOPE_LINE;
                                break;
                        }

                        switch(arg1) { // Ceiling
                            case 1: // Front
                                if (sidefront->sector == sector)
                                    return SLOPE_LINE;
                                break;
                            case 2: // Back
                                if (sideback->sector == sector)
                                    return SLOPE_LINE;
                                break;
                        }
                    }
                }
            }
        }
    }

    // Find if the sector is created with 3 lines
    uint8_t linesPerThisSector = 0;
    linedef_t* lines[3];
    for (uint32_t l = 0; l < linedefCount; l++) {
        linedef_t* line = &linedefs[l];
        sidedef_t* sidefront = line->sidefront;
        sidedef_t* sideback = line->sideback;

        if (sidefront && (sidefront->sector == sector)) {
            if (linesPerThisSector < 3)
                lines[linesPerThisSector] = line;
            linesPerThisSector++;
            continue; //I'd like to ignore lines that point to the same sector with both sides
        }

        if (sideback && (sideback->sector == sector)) {
            if (linesPerThisSector < 3)
                lines[linesPerThisSector] = line;
            linesPerThisSector++;
            continue; //I'd like to ignore lines that point to the same sector with both sides
        }
    }

    if (linesPerThisSector == 3) {
        // Check if any vertex of the line has height defined
        for (uint8_t l = 0; l < 3; l++) {
            linedef_t* line = lines[l];
            vertex_t* v1 = line->v1;
            vertex_t* v2 = line->v2;

            if (getFieldValueFromBlock(v1->block, ZFLOOR_STR) || getFieldValueFromBlock(v1->block, ZCEILING_STR))
                return SLOPE_VERTEX;

            if (getFieldValueFromBlock(v2->block, ZFLOOR_STR) || getFieldValueFromBlock(v2->block, ZCEILING_STR))
                return SLOPE_VERTEX;
        }
    }


    return 0;
}

// Make things that do not use angles face East (angle 0)
void MAP_RemoveAngleFromThings(void)
{
    printf("Adjusting no-angle Things to face East... ");
    block_t* b;
    bufferA = 0; // thing count

    for (uint32_t x = 0; x < blockCount; x++) {
        b = &blocks[x];

        if (!strncmp(b->header, THING_STR, 5)) {
            uint32_t type = getIntValueFromBlock(b, "type");
            for (uint16_t a = 0; config.thingTypesNoAngle[a]; a++) {
                if (type == config.thingTypesNoAngle[a]) {
                    BLOCK_RemoveField(b, "angle");
                    bufferA++;
                    break;
                }
            }
        }
    }

    printf("%s (processed %u things)\n", DONE_STR, bufferA);
}

// Remove UDMF fields that match the default values
void MAP_RemoveFieldsWithDefaults()
{
    printf("Removing %s fields that match the default values... ", UDMF_STR);
    uint8_t levelElement;
    for (uint32_t b = 0; b < blockCount; b++) { // for each block
        if (!strncmp(blocks[b].header, LINEDEF_STR, 7))
            levelElement = LEVEL_LINEDEF;
        else if (!strncmp(blocks[b].header, SIDEDEF_STR, 7))
            levelElement = LEVEL_SIDEDEF;
        else if (!strncmp(blocks[b].header, SECTOR_STR, 6))
            levelElement = LEVEL_SECTOR;
        else if (!strncmp(blocks[b].header, THING_STR, 5))
            levelElement = LEVEL_THING;
        else
            continue;

        uint8_t y = 0;
        while (y < blocks[b].fieldsCount) {
            int match = 0;
            for (uint16_t x = 0; config.defaultValues[levelElement][x].key; x++) {
                if (!strcmp(config.defaultValues[levelElement][x].key, blocks[b].fields[y].key) && !strcmp(config.defaultValues[levelElement][x].value, blocks[b].fields[y].value)) {
                    BLOCK_RemoveField(&blocks[b], blocks[b].fields[y].key);
                    match = 1;
                    break; // restart at same y, as fields have shifted
                }
            }
            if (!match)
                y++;
        }
    }
    puts(DONE_STR);
}

void MAP_RemoveUnseenFlatTextures(void)
{
    printf("Removing flat textures from non-visible sector surfaces... ");

    for (uint32_t s = 0; s < sectorCount; s++) {
        block_t *sector = sectors[s].block;

        // Ignore sloped sectors
        if (sectors[s].slope != SLOPE_NONE)
            continue;

        int16_t fh = (int16_t)getIntValueFromBlock(sector, FLOORHEIGHT_STR);
        int16_t ch = (int16_t)getIntValueFromBlock(sector, CEILINGHEIGHT_STR);

        // v5.0: '>=' was really uncool here for mappers when they intentionaly made 0-height FOFs
        if (fh > ch) {
            const char *fflat = getFieldValueFromBlock(sector, TEXTUREFLOOR_STR);
            if (fflat && !strcmp(fflat, F_SKY1_STR)) {

            } else {
                BLOCK_RemoveField(sector, TEXTUREFLOOR_STR);
            }

            const char *cflat = getFieldValueFromBlock(sector, TEXTURECEILING_STR);
            if (cflat && !strcmp(cflat, F_SKY1_STR)) {

            } else {
                BLOCK_RemoveField(sector, TEXTURECEILING_STR);
            }
        }
    }

    puts(DONE_STR);
}


// Remove hidden wall textures
void MAP_RemoveUnseenSideTextures(void)
{
    printf("Removing textures from non-visible side surfaces... ");

    for (uint32_t l = 0; l < linedefCount; l++) {
        linedef_t* linedef = &linedefs[l];
        sidedef_t* sidefront = linedef->sidefront;
        sidedef_t* sideback = linedef->sideback;
        sector_t* sectorfront = 0;
        sector_t* sectorback = 0;

        int16_t ffh = 0;
        int16_t fch = 0;
        int16_t bfh = 0;
        int16_t bch = 0;

        if (sidefront) {
            sectorfront = sidefront->sector;
            if (sectorfront->slope != SLOPE_NONE)
                continue; // We might accidentally remove visible textures
            ffh = (int16_t)getIntValueFromBlock(sectorfront->block, FLOORHEIGHT_STR);
            fch = (int16_t)getIntValueFromBlock(sectorfront->block, CEILINGHEIGHT_STR);
        }

        if (sideback) {
            sectorback = sideback->sector;
            if (sectorback->slope != SLOPE_NONE)
                continue; // We might accidentally remove visible textures
            bfh = (int16_t)getIntValueFromBlock(sectorback->block, FLOORHEIGHT_STR);
            bch = (int16_t)getIntValueFromBlock(sectorback->block, CEILINGHEIGHT_STR);
        }

        if (sidefront && sideback) {
            // Floors
            if (ffh >= bfh)
                BLOCK_RemoveField(sidefront->block, TEXTUREBOTTOM_STR);

            if (ffh <= bfh)
                BLOCK_RemoveField(sideback->block, TEXTUREBOTTOM_STR);

            // Ceilings
            if (fch >= bch)
                BLOCK_RemoveField(sideback->block, TEXTURETOP_STR);

            if (fch <= bch)
                BLOCK_RemoveField(sidefront->block, TEXTURETOP_STR);

            // Floors over ceilings
            // ex. Front Floor is higher than Back Ceiling
            if (ffh >= bch) {
                BLOCK_RemoveField(sidefront->block, TEXTUREBOTTOM_STR);
                BLOCK_RemoveField(sideback->block, TEXTURETOP_STR);
            }

            if (bfh >= fch) {
                BLOCK_RemoveField(sidefront->block, TEXTURETOP_STR);
                BLOCK_RemoveField(sideback->block, TEXTUREBOTTOM_STR);
            }

        }
    }

    puts(DONE_STR);
}

// Remove wall textures from lines with texture-independent Special defined
void MAP_RemoveSpecialLineTextures(void)
{
    printf("Removing textures from lines with texture-independent Specials... ");

    for (uint32_t l = 0; l < linedefCount; l++) {
        linedef_t* linedef = &linedefs[l];
        uint16_t special = (uint16_t)getIntValueFromBlock(linedef->block, SPECIAL_STR);

        if (!special)
            continue;

        for (uint16_t s = 0; config.linedefSpecialsNoTexture[s]; s++) {
            if (special == config.linedefSpecialsNoTexture[s]) {
                if (linedef->sidefront) {
                    BLOCK_RemoveField(linedef->sidefront->block, TEXTURETOP_STR);
                    BLOCK_RemoveField(linedef->sidefront->block, TEXTUREMIDDLE_STR);
                    BLOCK_RemoveField(linedef->sidefront->block, TEXTUREBOTTOM_STR);
                }

                if (linedef->sideback) {
                    BLOCK_RemoveField(linedef->sideback->block, TEXTURETOP_STR);
                    BLOCK_RemoveField(linedef->sideback->block, TEXTUREMIDDLE_STR);
                    BLOCK_RemoveField(linedef->sideback->block, TEXTUREBOTTOM_STR);
                }

                break;
            }
        }
    }

    puts(DONE_STR);
}

// Merge identical sectors
// This function should be O(n) complex
void MAP_MergeSectors(void)
{
    printf("Merging identical sectors... ");

    uint32_t oldSectorCount = sectorCount;
    if (!oldSectorCount) {
        puts(DONE_STR);
        return;
    }

    uint32_t tableSize = 1;
    while(tableSize < 2 * oldSectorCount)
        tableSize <<= 1;

    uint32_t* bucketHead = (uint32_t*)malloc(tableSize * sizeof(uint32_t));
    uint32_t* nextUnique = (uint32_t*)malloc(oldSectorCount * sizeof(uint32_t));
    uint32_t* bucketHash = (uint32_t*)malloc(oldSectorCount * sizeof(uint32_t));
    uint32_t* remap      = (uint32_t*)malloc(oldSectorCount * sizeof(uint32_t));
    uint8_t*  alive      = (uint8_t*)calloc(oldSectorCount, 1);
    sector_t* newSectors = (sector_t*)malloc(oldSectorCount * sizeof(sector_t));

    if (!(bucketHead && nextUnique && bucketHash && remap && alive && newSectors)) {
        fprintf(stderr, "%s %s %s sector merge hash table\n", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR);
        free(bucketHead);
        free(nextUnique);
        free(bucketHash);
        free(remap);
        free(alive);
        free(newSectors);
        return;
    }

    for (uint32_t i = 0; i < tableSize; i++)
        bucketHead[i] = UINT32_MAX;
    for (uint32_t i = 0; i < oldSectorCount; i++)
        remap[i] = UINT32_MAX;

    // Phase 1: deduplicate sectors
    uint32_t newSectorCount = 0;
    for (uint32_t s = 0; s < oldSectorCount; s++) {
        sector_t* sec = &sectors[s];

        // Threat sloped sectors as unique
        // Merging them would ruing the slope
        if (sec->slope != SLOPE_NONE) {
            newSectors[newSectorCount] = *sec;
            remap[s] = newSectorCount;
            alive[s] = 1;
            newSectorCount++;
            continue;
        }

        uint32_t h = hashBlock(sec->block);
        uint32_t b = h & (tableSize - 1);

        uint32_t found = UINT32_MAX;
        for (uint32_t cand = bucketHead[b]; cand != UINT32_MAX; cand = nextUnique[cand]) {
            if (bucketHash[cand] == h &&
                BOOL_AreBlocksEqual(sec->block, newSectors[cand].block)) {
                found = cand;
                break;
            }
        }

        if (found != UINT32_MAX) {
            remap[s] = found;
        } else {
            uint32_t id = newSectorCount;
            newSectors[id] = *sec;
            bucketHash[id] = h;
            nextUnique[id] = bucketHead[b];
            bucketHead[b] = id;
            remap[s] = id;
            alive[s] = 1;
            newSectorCount++;
        }
    }

    // New sector ID is the order of first appearance; install before fixing pointers
    memcpy(sectors, newSectors, newSectorCount * sizeof(sector_t));
    sectorCount = newSectorCount;

    // Phase 2: point every sidedef at its new sector, and update TEXTMAP output
    for (uint32_t i = 0; i < sidedefCount; i++) {
        sidedef_t* side = &sidedefs[i];
        long oldID = getIntValueFromBlock(side->block, SECTOR_STR);
        if (oldID < 0 || (uint64_t)oldID >= oldSectorCount)
            continue;

        uint32_t newID = remap[oldID];
        char numBuf[16];
        snprintf(numBuf, sizeof(numBuf), "%u", newID);
        BLOCK_SetField(side->block, SECTOR_STR, numBuf);
        side->sector = &sectors[newID];
    }

    // Phase 3: retire duplicate sector blocks (blocks[] order == old sectors[] order)
    uint32_t s = 0;
    for (uint32_t i = 0; i < blockCount; i++) {
        block_t* blk = &blocks[i];
        if (strncmp(blk->header, SECTOR_STR, 6))
            continue;

        if (!alive[s]) {
            for (uint8_t f = 0; f < blk->fieldsCount; f++) {
                free(blk->fields[f].key);
                free(blk->fields[f].value);
            }
            free(blk->fields);
            blk->fields = 0;
            blk->fieldsCount = 0;
            blk->header[0] = '\0'; // skipped by TEXTMAP_Generate
        }
        s++;
    }

    free(bucketHead);
    free(nextUnique);
    free(bucketHash);
    free(remap);
    free(alive);
    free(newSectors);

    printf("%s (before: %u sectors, after: %u)\n", DONE_STR, oldSectorCount, newSectorCount);
}

// Merge identical sidedefs
// This function should be O(n) complex
// It is recommended to Merge Sectors first, as there will be less unique sidedefs
void MAP_MergeSidedefs(void)
{
    printf("Merging identical sidedefs... ");
    uint32_t oldSidedefCount = sidedefCount;
    if (!oldSidedefCount) {
        puts(DONE_STR);
        return;
    }

    uint32_t tableSize = 1;
    while (tableSize < 2u * oldSidedefCount)
        tableSize <<= 1;

    uint32_t* bucketHead   = (uint32_t*)malloc(tableSize * sizeof(uint32_t));
    uint32_t* nextUnique   = (uint32_t*)malloc(oldSidedefCount * sizeof(uint32_t));
    uint32_t* bucketHash   = (uint32_t*)malloc(oldSidedefCount * sizeof(uint32_t));
    uint32_t* remap        = (uint32_t*)malloc(oldSidedefCount * sizeof(uint32_t));
    uint8_t*  alive        = (uint8_t*)calloc(oldSidedefCount, 1);
    sidedef_t* newSidedefs = (sidedef_t*)malloc(oldSidedefCount * sizeof(sidedef_t));

    if (!(bucketHead && nextUnique && bucketHash && remap && alive && newSidedefs)) {
        fprintf(stderr, "%s %s %s sidedef merge hash table\n", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR);
        free(bucketHead);
        free(nextUnique);
        free(bucketHash);
        free(remap);
        free(alive);
        free(newSidedefs);
        return;
    }

    for (uint32_t i = 0; i < tableSize; i++)
        bucketHead[i] = UINT32_MAX;
    for (uint32_t i = 0; i < oldSidedefCount; i++)
        remap[i] = UINT32_MAX;

    // Phase 1: deduplicate sidedef blocks.
    // hashBlock() / BOOL_AreBlocksEqual() cover every field, including "sector",
    // so sidedefs facing different (unmerged) sectors are never merged.
    uint32_t newSidedefCount = 0;
    for (uint32_t d = 0; d < oldSidedefCount; d++) {
        sidedef_t* side = &sidedefs[d];
        uint32_t h = hashBlock(side->block);
        uint32_t b = h & (tableSize - 1);

        uint32_t found = UINT32_MAX;
        for (uint32_t cand = bucketHead[b]; cand != UINT32_MAX; cand = nextUnique[cand]) {
            if (bucketHash[cand] == h &&
                BOOL_AreBlocksEqual(side->block, newSidedefs[cand].block)) {
                found = cand;
                break;
            }
        }

        if (found != UINT32_MAX) {
            remap[d] = found;
        } else {
            uint32_t id = newSidedefCount;
            newSidedefs[id] = *side;
            bucketHash[id] = h;
            nextUnique[id] = bucketHead[b];
            bucketHead[b] = id;
            remap[d] = id;
            alive[d] = 1;
            newSidedefCount++;
        }
    }

    // New sidedef ID is the order of first appearance; install before fixing linedef pointers
    memcpy(sidedefs, newSidedefs, newSidedefCount * sizeof(sidedef_t));
    sidedefCount = newSidedefCount;

    // Phase 2: point every linedef side at its new sidedef, and update TEXTMAP output
    for (uint32_t l = 0; l < linedefCount; l++) {
        linedef_t* line = &linedefs[l];
        block_t* blk = line->block;

        if (BOOL_BlockHasField(blk, SIDEFRONT_STR)) {
            long oldID = getIntValueFromBlock(blk, SIDEFRONT_STR);
            if (oldID >= 0 && (uint64_t)oldID < oldSidedefCount) {
                uint32_t newID = remap[(uint32_t)oldID];
                char numBuf[16];
                snprintf(numBuf, sizeof(numBuf), "%u", newID);
                BLOCK_SetField(blk, SIDEFRONT_STR, numBuf);
                line->sidefront = &sidedefs[newID];
            }
        }

        if (BOOL_BlockHasField(blk, SIDEBACK_STR)) {
            long oldID = getIntValueFromBlock(blk, SIDEBACK_STR);
            if (oldID >= 0 && (uint64_t)oldID < oldSidedefCount) {
                uint32_t newID = remap[(uint32_t)oldID];
                char numBuf[16];
                snprintf(numBuf, sizeof(numBuf), "%u", newID);
                BLOCK_SetField(blk, SIDEBACK_STR, numBuf);
                line->sideback = &sidedefs[newID];
            }
        }
    }

    // Phase 3: retire duplicate sidedef blocks (blocks[] order == old sidedefs[] order)
    uint32_t d = 0;
    for (uint32_t i = 0; i < blockCount; i++) {
        block_t* blk = &blocks[i];
        if (strncmp(blk->header, SIDEDEF_STR, 7))
            continue;

        if (!alive[d]) {
            for (uint8_t f = 0; f < blk->fieldsCount; f++) {
                free(blk->fields[f].key);
                free(blk->fields[f].value);
            }
            free(blk->fields);
            blk->fields = 0;
            blk->fieldsCount = 0;
            blk->header[0] = '\0'; // skipped by TEXTMAP_Generate
        }
        d++;
    }

    free(bucketHead);
    free(nextUnique);
    free(bucketHash);
    free(remap);
    free(alive);
    free(newSidedefs);

    printf("%s (before: %u sidedefs, after: %u)\n", DONE_STR, oldSidedefCount, newSidedefCount);
}

// Tokenize TEXTMAP into block structures (block_t)
void TEXTMAP_Parse(char* textmapdata)
{
    char* ptr = textmapdata;
    while (*ptr) {
        // skip whitespace and comments at top-level
        if (*ptr == '/' && ptr[1] == '/') {
            ptr += 2;
            while (*ptr && *ptr != '\n')
                ptr++;
            if (*ptr)
                ptr++;
            continue;
        }
        if (*ptr == '/' && ptr[1] == '*') {
            ptr += 2;
            while (*ptr && !(ptr[0] == '*' && ptr[1] == '/'))
                ptr++;
            if (*ptr)
                ptr += 2;
            continue;
        }
        if (isspace(*ptr)) {
            ptr++;
            continue;
        }

        // namespace
        if (!strncmp(ptr, NAMESPACE_STR, 9)) {
            ptr += 9;
            while (isspace(*ptr))
                ptr++;
            if (*ptr == '=')
                ptr++;
            while (isspace(*ptr))
                ptr++;
            if (*ptr == '"') {
                ptr++;
                char* start = ptr;
                while (*ptr && *ptr != '"')
                    ptr++;
                size_t len = ptr - start;
                namespaceValue = (char*)malloc(len + 1);
                memcpy(namespaceValue, start, len);
                namespaceValue[len] = '\0';
                if (*ptr == '"')
                    ptr++;
            }

            // determine engine
            if (PROGRAM_FLAGS & PFLAG_CUSTOMCONFIG) {
                gameEngine = ENGINE_UNKNOWN;
            } else {
                if (namespaceValue) {
                    if (!strncmp(namespaceValue, "doom", 4))
                        gameEngine = ENGINE_DOOM;
                    else if (!strncmp(namespaceValue, "heretic", 7))
                        gameEngine = ENGINE_HERETIC;
                    else if (!strncmp(namespaceValue, "hexen", 5))
                        gameEngine = ENGINE_HEXEN;
                    else if (!strncmp(namespaceValue, "strife", 6))
                        gameEngine = ENGINE_STRIFE;
                    else if (!strncmp(namespaceValue, "zdoom", 5))
                        gameEngine = ENGINE_ZDOOM;
                    else if (!strncmp(namespaceValue, "srb2", 4))
                        gameEngine = ENGINE_SRB2;
                    else
                        gameEngine = ENGINE_UNKNOWN;
                } else {
                    gameEngine = ENGINE_UNKNOWN;
                }
            }

            // skip until semicolon
            while (*ptr && *ptr != ';')
                ptr++;
            if (*ptr == ';')
                ptr++;
            continue;
        }

        // Read block header (skip leading whitespace and avoid consuming comments)
        char headerBuf[8];
        int hi = 0;

        // read header token until whitespace, '{' or comment start
        while (*ptr && *ptr != '{') {
            if ((*ptr == '/' && (ptr[1] == '/' || ptr[1] == '*')) || isspace(*ptr))
                break; // don't include comment start or whitespace in header
            if (hi < (int)sizeof(headerBuf) - 1)
                headerBuf[hi++] = *ptr;
            ptr++;
        }
        headerBuf[hi] = '\0';

        // If we didn't read a header (e.g. encountered comment or stray chars), skip comments and continue
        if (!hi) {
            // skip comments or stray characters until next top-level token
            if (*ptr == '/' && ptr[1] == '/') {
                ptr += 2;
                while (*ptr && *ptr != '\n')
                    ptr++;
                if (*ptr)
                    ptr++;
                continue;
            }
            if (*ptr == '/' && ptr[1] == '*') {
                ptr += 2;
                while (*ptr && !(ptr[0] == '*' && ptr[1] == '/'))
                    ptr++;
                if (*ptr)
                    ptr += 2;
                continue;
            }
            // if we hit '{' without a header, just skip it
            if (*ptr == '{') {
                ptr++;
                continue;
            }
            // otherwise continue to next iteration
            continue;
        }

        // Allocate space for the new block_t and add new block to the memory
        blocks = (block_t*)realloc(blocks, (blockCount + 1) * sizeof(block_t));
        if (!blocks) {
            free(blocks);
            fprintf(stderr, "%s %s re%s the blocks array for the new block\n", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR);
            exit(1);
        }
        block_t* blk = &blocks[blockCount];
        memset(blk, 0, sizeof(block_t));
        snprintf(blk->header, sizeof(blk->header), "%s", headerBuf);

        // skip whitespace/comments between header and '{'
        while (*ptr) {
            if (isspace(*ptr)) {
                ptr++;
                continue;
            }
            if (*ptr == '/' && ptr[1] == '/') {
                ptr += 2;
                while (*ptr && *ptr != '\n')
                    ptr++;
                if (*ptr)
                    ptr++;
                continue;
            }
            if (*ptr == '/' && ptr[1] == '*') {
                ptr += 2;
                while (*ptr && !(ptr[0] == '*' && ptr[1] == '/'))
                    ptr++;
                if (*ptr)
                    ptr += 2;
                continue;
            }
            break;
        }
        if (*ptr == '{')
            ptr++;

        // Parse fields inside block
        while (*ptr) {
            // skip whitespace and comments
            if (*ptr == '/' && ptr[1] == '/') {
                ptr += 2;
                while (*ptr && *ptr != '\n')
                    ptr++;
                if (*ptr)
                    ptr++;
                continue;
            }
            if (*ptr == '/' && ptr[1] == '*') {
                ptr += 2;
                while (*ptr && !(ptr[0] == '*' && ptr[1] == '/'))
                    ptr++;
                if (*ptr)
                    ptr += 2;
                continue;
            }
            if (isspace(*ptr)) {
                ptr++;
                continue;
            }
            if (*ptr == '}') {
                ptr++;
                break;
            }

            // read key
            char key[128];
            int ki = 0;
            while (*ptr && *ptr != '=' && *ptr != '}' && !isspace(*ptr)) {
                if (ki < (int)sizeof(key) - 1)
                    key[ki++] = *ptr;
                ptr++;
            }
            key[ki] = '\0';
            while (isspace(*ptr))
                ptr++;
            if (*ptr == '=')
                ptr++;
            while (isspace(*ptr))
                ptr++;

            // read value
            char value[1024];
            int vi = 0;
            if (*ptr == '"') {
                value[vi++] = '"';
                ptr++;
                while (*ptr && *ptr != '"') {
                    if (vi < (int)sizeof(value) - 1)
                        value[vi++] = *ptr;
                    ptr++;
                }
                if (*ptr == '"') {
                    if (vi < (int)sizeof(value) - 1)
                        value[vi++] = '"';
                    ptr++;
                }
            } else {
                while (*ptr && *ptr != ';' && *ptr != '}') {
                    if (vi < (int)sizeof(value) - 1)
                        value[vi++] = *ptr;
                    ptr++;
                }
            }
            value[vi] = '\0';

            if (BOOL_IsStrFloat(value))
                FLOAT_TrimValue(value);
            BLOCK_AddField(blk, key, value);

            // advance past semicolon if present
            if (*ptr == ';')
                ptr++;
        }

        blockCount++;
    }

    // Remove trailing empty blocks
    while (blockCount > 0 && blocks[blockCount - 1].fieldsCount == 0) {
        free(blocks[blockCount - 1].fields);
        blockCount--;
    }
}

// Fill the global verticies, linedefs, sidedefs and sectors arrays with the references to blocks
// For easier lookup
void TEXTMAP_BuildReferences(void)
{
    // Count the amount of elements in map
    sectorCount = 0;
    sidedefCount = 0;
    linedefCount = 0;
    vertexCount = 0;
    for (uint32_t i = 0; i < blockCount; i++) {
        if (!strncmp(blocks[i].header, SECTOR_STR, 6))
            sectorCount++;
        if (!strncmp(blocks[i].header, SIDEDEF_STR, 7))
            sidedefCount++;
        if (!strncmp(blocks[i].header, LINEDEF_STR, 7))
            linedefCount++;
        if (!strncmp(blocks[i].header, VERTEX_STR, 6))
            vertexCount++;
    }

    // Memory allocation

    // Sectors
    sectors = (sector_t*)realloc(sectors, sectorCount * sizeof(sector_t));
    if (sectorCount && !sectors) {
        fprintf(stderr, "%s %s (re)%s the %s array\n", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR, SECTOR_STR);
        exit(1);
    }
    memset(sectors, 0, sectorCount * sizeof(sector_t));

    // Sidedefs
    sidedefs = (sidedef_t*)realloc(sidedefs, sidedefCount * sizeof(sidedef_t));
    if (sidedefCount && !sidedefs) {
        fprintf(stderr, "%s %s (re)%s the %s array\n", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR, SIDEDEF_STR);
        exit(1);
    }
    memset(sidedefs, 0, sidedefCount * sizeof(sidedef_t));

    // Linedefs
    linedefs = (linedef_t*)realloc(linedefs, linedefCount * sizeof(linedef_t));
    if (linedefCount && !linedefs) {
        fprintf(stderr, "%s %s (re)%s the %s array\n", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR, LINEDEF_STR);
        exit(1);
    }
    memset(linedefs, 0, linedefCount * sizeof(linedef_t));

     // Verticies
    verticies = (vertex_t*)realloc(verticies, vertexCount * sizeof(vertex_t));
    if (vertexCount && !verticies) {
        fprintf(stderr, "%s %s (re)%s the %s array\n", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR, VERTEX_STR);
        exit(1);
    }
    memset(verticies, 0, vertexCount * sizeof(vertex_t));


    // Assign block references
    uint32_t sectorID = 0;
    uint32_t sidedefID = 0;
    uint32_t linedefID = 0;
    uint32_t vertexID = 0;

    for (uint32_t i = 0; i < blockCount; i++) {
        block_t *b = &blocks[i];
        if (!strncmp(b->header, SECTOR_STR, 6)) {
            sectors[sectorID].block = b;
            sectorID++;
        } else if (!strncmp(b->header, SIDEDEF_STR, 7)) {
            sidedefs[sidedefID].block = b;
            sidedefID++;
        } else if (!strncmp(b->header, LINEDEF_STR, 7)) {
            linedefs[linedefID].block = b;
            linedefID++;
        } else if (!strncmp(b->header, VERTEX_STR, 6)) {
            verticies[vertexID].block = b;
            vertexID++;
        }
    }

    // Assign sidedef->sector pointers
    for (uint32_t i = 0; i < sidedefCount; i++) {
        sidedef_t *side = &sidedefs[i];
        const char* sectorNum_str = getFieldValueFromBlock(side->block, SECTOR_STR);
        if (!sectorNum_str)
            continue;

        uint32_t sectorNum = (uint32_t)strtol(sectorNum_str, 0, 10);
        if (sectorNum < sectorCount)
            side->sector = &sectors[sectorNum];
    }

    // Assign linedef->vertex and linedef->sidedef pointers
    for (uint32_t i = 0; i < linedefCount; i++) {
        linedef_t *line = &linedefs[i];
        long value;

        value = getIntValueFromBlock(line->block, "v1");
        if ((value >= 0) && ((uint32_t)value < vertexCount)) {
            line->v1 = &verticies[value];
        } else {
            fprintf(stderr, "%s %s %d's v1 points out of bounds (v1 is %ld)'\n", ERROR_STR, LINEDEF_STR, i, value);
            exit(1);
        }


        value = getIntValueFromBlock(line->block, "v2");
        if ((value >= 0) && ((uint32_t)value < vertexCount)) {
            line->v2 = &verticies[value];
        } else {
            fprintf(stderr, "%s %s %d's v2 points out of bounds (v2 is %ld)'\n", ERROR_STR, LINEDEF_STR, i, value);
            exit(1);
        }

        if (BOOL_BlockHasField(line->block, SIDEFRONT_STR)) {
            value = getIntValueFromBlock(line->block, SIDEFRONT_STR);
            if ((value >= 0) && ((uint32_t)value < sidedefCount)) {
                line->sidefront = &sidedefs[value];
            } else {
                fprintf(stderr, "%s %s %d's %s points out of bounds (%s is %ld)'\n", ERROR_STR, LINEDEF_STR, i, SIDEFRONT_STR, SIDEFRONT_STR, value);
                exit(1);
            }
        } else {
            line->sidefront = 0;
        }

        if (BOOL_BlockHasField(line->block, SIDEBACK_STR)) {
            value = getIntValueFromBlock(line->block, SIDEBACK_STR);
            if ((value >= 0) && ((uint32_t)value < sidedefCount)) {
                line->sideback = &sidedefs[value];
            } else {
                fprintf(stderr, "%s %s %d's %s points out of bounds (%s is %ld)'\n", ERROR_STR, LINEDEF_STR, i, SIDEBACK_STR, SIDEBACK_STR, value);
                exit(1);
            }
        } else {
            line->sideback = 0;
        }
    }

    // Predetermine sectors that are a slope
    for (uint32_t i = 0; i < sectorCount; i++) {
        sector_t* sector = &sectors[i];
        sector->slope = getSectorSlopeType(sector);
    }
}

// Generate a new TEXTMAP lump using the blocks data from memory
char* TEXTMAP_Generate(void)
{
    uint32_t allocated = 0x100000; // 1024*1024 bytes
    uint32_t used = 0;
    char* out = (char*)malloc(allocated);
    if (!out) {
        fprintf(stderr, "%s %s %s the new %s lump\n", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR, TEXTMAP_STR);
        return 0;
    }

    used += snprintf(out, allocated, "%s=\"%s\";", NAMESPACE_STR, namespaceValue);

    for (uint32_t b = 0; b < blockCount; b++) {
        block_t* blk = &blocks[b];

        if (!blk->header[0])
            continue;

        // Calculate the character length of the block we are about to write
        uint32_t block_len = strlen(blocks[b].header) + 2;
        for (uint8_t p = 0; p < blk->fieldsCount; p++) {
            block_len += strlen(blk->fields[p].key) + strlen(blk->fields[p].value) + 2;
        }

        // If the buffer is going to be bigger than the amout of space we allocated, allocate more memory
        if (used + block_len + 1 > allocated) {
            allocated = used + block_len + 1;
            out = (char*)realloc(out, allocated);
            if (!out) {
                free(out);
                fprintf(stderr, "%s %s re%s the new %s lump (%u %s)\n", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR, TEXTMAP_STR, allocated, BYTES_STR);
                return 0;
            }
        }

        // Write the data itself
        used += snprintf(out + used, allocated - used, "%s{", blocks[b].header);
        for (uint8_t p = 0; p < blocks[b].fieldsCount; p++) {
            used += snprintf(out + used, allocated - used, "%s=%s;", blocks[b].fields[p].key, blocks[b].fields[p].value);
        }
        used += snprintf(out + used, allocated - used, "}");
    }

    // Final newline
    if (used + 1 > allocated) {
        allocated += 2;
        out = (char*)realloc(out, allocated);
        if (!out) {
            free(out);
            fprintf(stderr, "%s %s re%s the new %s lump (%u %s)\n", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR, TEXTMAP_STR, allocated, BYTES_STR);
            return 0;
        }
    }
    out[used++] = '\n';
    out[used] = 0;
    return out;
}
