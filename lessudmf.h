#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#ifndef __LESSUDMF_H__
#define __LESSUDMF_H__

#include "block.h"

// Internal program flags
enum pflags {
    PFLAG_CONFIGLOADED = 1 << 1, // Game configuration file is loaded
    PFLAG_CUSTOMCONFIG = 1 << 2, // Custom game configuration file is used
    PFLAG_REMOVETEXTURE = 1 << 3, // Remove line textures that are hidden by sector height differences
    PFLAG_REMOVETEXTURE_SPEC = 1 << 4, // Remove line textures on special linedefs
    PFLAG_REMOVEFLATS = 1 << 5, // Remove sector flat textures that are hidden by sector height differences
    PFLAG_MERGESECTORS = 1 << 6, // Merge indentical sectors
    PFLAG_MERGESIDEDEFS = 1 << 7, // Merge indentical sidedefs
    PFLAG_FACETHINGSEAST = 1 << 8, // Make angle-independent things to face East
    PFLAG_REMOVEDEFAULTS = 1 << 9 // Remove UDMF fields with default values
};

// Game engines
enum {
    ENGINE_UNKNOWN, // unknown engine, some program features will be disabled
    ENGINE_DOOM, // currently unsupported
    ENGINE_HERETIC, // currently unsupported
    ENGINE_HEXEN, // currently unsupported
    ENGINE_STRIFE, // currently unsupported
    ENGINE_ZDOOM, // currently unsupported
    ENGINE_SRB2, // Sonic Robo Blast 2
};

// Level elements
enum {
    LEVEL_VERTEX,
    LEVEL_LINEDEF,
    LEVEL_SIDEDEF,
    LEVEL_SECTOR,
    LEVEL_THING
};

// Lump
typedef struct {
    char name[8];
    uint32_t address;
    uint32_t size;
} lump_t;


extern uint8_t gameEngine, gameEngine_last;
extern char* namespaceValue;
extern uint32_t bufferA, bufferB;
extern char buffer_str[];
extern enum pflags PROGRAM_FLAGS;


// Remove trailing zeros from float values
const char* FLOAT_TrimValue(char* str);

#endif
