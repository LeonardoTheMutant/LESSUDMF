#ifndef __CONFIG_H__
#define __CONFIG_H__

#include "lessudmf.h"
#include "json.h"

enum configFlags {
    CFGFLAG_POLYGONSLOPE = 1, // Game supports slopes made with vertexes in triangular sectors
    CFGFLAG_BIT1 = 2, // Unused
    CFGFLAG_BIT2 = 4, // Unused
    CFGFLAG_BIT3 = 8, // Unused
    CFGFLAG_BIT4 = 16, // Unused
    CFGFLAG_BIT5 = 32, // Unused
    CFGFLAG_BIT6 = 64, // Unused
    CFGFLAG_BIT7 = 128, // Unused
};

typedef struct {
    uint32_t filesize;
    uint16_t* linedefSpecialsNoTexture;
    uint16_t* linedefSpecialsSlope;
    uint16_t* thingTypesNoAngle;
    char* buffer;
    char** sectorFieldsSlope;
    uint8_t flags;
    json_value* json;
    field_t* defaultValues[5];
} config_t;

extern FILE* configFile;
extern config_t config;

char CONFIG_Parse(config_t* config);
void CONFIG_Free(config_t* config);

#endif
