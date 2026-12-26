#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "strings.h"
#include "lessudmf.h"
#include "config.h"

FILE* configFile;
config_t config;

// Parse the game config file
char CONFIG_Parse(config_t* config)
{
    if (!config)
        return 0;
    if (!config->json)
        return 0;

    config->linedefSpecialsNoTexture = 0;
    config->linedefSpecialsSlope = 0;
    config->sectorFieldsSlope = 0;
    config->thingTypesNoAngle = 0;
    for (uint8_t x = 0; x < 5; x++)
        config->defaultValues[x] = 0;

    json_value* j = config->json;

    for (uint16_t x = 0; x < j->u.object.length; x++) {
        if (!strncmp(j->u.object.values[x].name, NAMESPACE_STR, 9) && gameEngine != ENGINE_UNKNOWN) {
            // Cancel parsing if the config is made for another game

            if (strcmp(j->u.object.values[x].value->u.string.ptr, namespaceValue)) {
                fprintf(stderr, "%s %s is made for \"%s\", not for \"%s\" game engine\n", ERROR_STR, CONFIGFILE_STR, j->u.object.values[x].value->u.string.ptr, namespaceValue);
                return 0;
            }
        }

        //
        // LINEDEF
        //
        else if (!strncmp(j->u.object.values[x].name, LINEDEF_STR, 7) && j->u.object.values[x].value->type == json_object) {

            for (uint16_t i = 0; i < j->u.object.values[x].value->u.object.length; i++) {
                bufferB = j->u.object.values[x].value->u.object.values[i].value->type;

                if (!strcmp(j->u.object.values[x].value->u.object.values[i].name, "specialsNoTexture") && bufferB == json_array) {
                    // found array containing Linedef Special types that *do not* require sidefes textures

                    bufferA = j->u.object.values[x].value->u.object.values[i].value->u.array.length;
                    bufferA = (bufferA ? bufferA : 1);

                    // Allocate memory
                    config->linedefSpecialsNoTexture = (uint16_t*)malloc((bufferA + 1) * sizeof(uint16_t));
                    if (!config->linedefSpecialsNoTexture) {
                        fprintf(stderr, "%s %s %s the non-textured Linedef Special types array", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR);
                        return 0;
                    }

                    // Copy data from JSON
                    for (uint16_t a = 0; a < bufferA; a++) {
                        config->linedefSpecialsNoTexture[a] = j->u.object.values[x].value->u.object.values[i].value->u.array.values[a]->u.integer;
                    }

                    config->linedefSpecialsNoTexture[bufferA] = 0;
                }

                else if (!strcmp(j->u.object.values[x].value->u.object.values[i].name, "specialsSlope") && bufferB == json_array) {
                    // found array containing Linedef Special types that create slopes

                    bufferA = j->u.object.values[x].value->u.object.values[i].value->u.array.length;
                    bufferA = (bufferA ? bufferA : 1);

                    // Allocate memory
                    config->linedefSpecialsSlope = (uint16_t*)malloc((bufferA + 1) * sizeof(uint16_t));
                    if (!config->linedefSpecialsSlope) {
                        fprintf(stderr, "%s %s %s the slope Linedef Special types array", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR);
                        return 0;
                    }

                    // Copy data from JSON
                    for (uint16_t a = 0; a < bufferA; a++) {
                        config->linedefSpecialsSlope[a] = j->u.object.values[x].value->u.object.values[i].value->u.array.values[a]->u.integer;
                    }

                    config->linedefSpecialsSlope[bufferA] = 0;
                }

                else if (!strcmp(j->u.object.values[x].value->u.object.values[i].name, DEFAULTVALUES_STR) && bufferB == json_object) {
                    // found array containing default field values for Linedefs

                    bufferA = j->u.object.values[x].value->u.object.values[i].value->u.object.length;
                    bufferA = (bufferA ? bufferA : 1);

                    // Allocate memory
                    config->defaultValues[LEVEL_LINEDEF] = (field_t*)malloc((bufferA + 1) * sizeof(field_t));
                    if (!config->defaultValues[LEVEL_LINEDEF]) {
                        fprintf(stderr, "%s %s %s the Linedef default values list", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR);
                        return 0;
                    }

                    // Copy data from JSON
                    for (uint16_t a = 0; a < bufferA; a++) {
                        // key
                        size_t key_strlength = strlen(j->u.object.values[x].value->u.object.values[i].value->u.object.values[a].name) + 1;
                        char *key = (char*)malloc(key_strlength * sizeof(char));
                        if (!key) {
                            fprintf(stderr, "%s %s %s the key field for default values of %s \n", WARNING_STR, FAILEDTO_STR, ALLOCATEFOR_STR, LINEDEF_STR);
                            exit(1);
                        }
                        memcpy(key, j->u.object.values[x].value->u.object.values[i].value->u.object.values[a].name, key_strlength);
                        config->defaultValues[LEVEL_LINEDEF][a].key = key;

                        // value
                        size_t value_strlength = strlen(j->u.object.values[x].value->u.object.values[i].value->u.object.values[a].value->u.string.ptr) + 1;
                        char *value = (char*)malloc(value_strlength * sizeof(char));
                        if (!value) {
                            fprintf(stderr, "%s %s %s the value field for default values of %s \n", WARNING_STR, FAILEDTO_STR, ALLOCATEFOR_STR, LINEDEF_STR);
                            exit(1);
                        }
                        memcpy(value, j->u.object.values[x].value->u.object.values[i].value->u.object.values[a].value->u.string.ptr, value_strlength);
                        config->defaultValues[LEVEL_LINEDEF][a].value = value;
                    }

                    config->defaultValues[LEVEL_LINEDEF][bufferA].key = 0;
                    config->defaultValues[LEVEL_LINEDEF][bufferA].value = 0;
                }
            }
        }

        //
        // SIDEDEF
        //
        else if (!strncmp(j->u.object.values[x].name, SIDEDEF_STR, 7) && j->u.object.values[x].value->type == json_object) {

            for (uint16_t i = 0; i < j->u.object.values[x].value->u.object.length; i++) {
                bufferB = j->u.object.values[x].value->u.object.values[i].value->type;

                if (!strcmp(j->u.object.values[x].value->u.object.values[i].name, DEFAULTVALUES_STR) && bufferB == json_object) {
                    // found array containing default field values for Sidedefs

                    bufferA = j->u.object.values[x].value->u.object.values[i].value->u.object.length;
                    bufferA = (bufferA ? bufferA : 1);

                    // Allocate memory
                    config->defaultValues[LEVEL_SIDEDEF] = (field_t*)malloc((bufferA + 1) * sizeof(field_t));
                    if (!config->defaultValues[LEVEL_SIDEDEF]) {
                        fprintf(stderr, "%s %s %s the Sidedef default values list", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR);
                        return 0;
                    }

                    // Copy data from JSON
                    for (uint16_t a = 0; a < bufferA; a++) {
                        // key
                        size_t key_strlength = strlen(j->u.object.values[x].value->u.object.values[i].value->u.object.values[a].name) + 1;
                        char *key = (char*)malloc(key_strlength * sizeof(char));
                        if (!key) {
                            fprintf(stderr, "%s %s %s the key field for default values of %s \n", WARNING_STR, FAILEDTO_STR, ALLOCATEFOR_STR, LINEDEF_STR);
                            exit(1);
                        }
                        memcpy(key, j->u.object.values[x].value->u.object.values[i].value->u.object.values[a].name, key_strlength);
                        config->defaultValues[LEVEL_SIDEDEF][a].key = key;

                        // value
                        size_t value_strlength = strlen(j->u.object.values[x].value->u.object.values[i].value->u.object.values[a].value->u.string.ptr) + 1;
                        char *value = (char*)malloc(value_strlength * sizeof(char));
                        if (!value) {
                            fprintf(stderr, "%s %s %s the value field for default values of %s \n", WARNING_STR, FAILEDTO_STR, ALLOCATEFOR_STR, LINEDEF_STR);
                            exit(1);
                        }
                        memcpy(value, j->u.object.values[x].value->u.object.values[i].value->u.object.values[a].value->u.string.ptr, value_strlength);
                        config->defaultValues[LEVEL_SIDEDEF][a].value = value;
                    }

                    config->defaultValues[LEVEL_SIDEDEF][bufferA].key = 0;
                    config->defaultValues[LEVEL_SIDEDEF][bufferA].value = 0;
                }
            }
        }

        //
        // SECTOR
        //
        else if (!strncmp(j->u.object.values[x].name, SECTOR_STR, 6) && j->u.object.values[x].value->type == json_object) {

            for (uint16_t i = 0; i < j->u.object.values[x].value->u.object.length; i++) {
                bufferB = j->u.object.values[x].value->u.object.values[i].value->type;

                if (!strcmp(j->u.object.values[x].value->u.object.values[i].name, "polygonSlope") && bufferB == json_boolean) {
                    // Found information about polygonal slopes support

                    if (j->u.object.values[x].value->u.object.values[i].value->u.boolean)
                        config->flags |= CFGFLAG_POLYGONSLOPE;
                    else
                        config->flags &= ~CFGFLAG_POLYGONSLOPE;
                }

                else if (!strcmp(j->u.object.values[x].value->u.object.values[i].name, "fieldsSlope") && bufferB == json_array) {
                    // found array containing sector UDMF fields that define slope

                    bufferA = j->u.object.values[x].value->u.object.values[i].value->u.array.length;
                    bufferA = (bufferA ? bufferA : 1);

                    // Allocate memory for the array
                    config->sectorFieldsSlope = (char**)malloc((bufferA + 1) * sizeof(char*));
                    if (!config->sectorFieldsSlope) {
                        fprintf(stderr, "%s %s %s the slope Sector fields array", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR);
                        return 0;
                    }

                    // Copy data from JSON
                    for (uint16_t a = 0; a < bufferA; a++) {
                        // copy the string
                        size_t field_strlength = strlen(j->u.object.values[x].value->u.object.values[i].value->u.array.values[a]->u.string.ptr) + 1;
                        char *value = (char*)malloc(field_strlength * sizeof(char));
                        if (!value) {
                            fprintf(stderr, "%s %s %s string (array index %d) in the slope Sector fields array", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR, a);
                            return 0;
                        }
                        memcpy(value, j->u.object.values[x].value->u.object.values[i].value->u.array.values[a]->u.string.ptr, field_strlength);
                        config->sectorFieldsSlope[a] = value;
                    }

                    config->sectorFieldsSlope[bufferA] = 0;
                }

                else if (!strcmp(j->u.object.values[x].value->u.object.values[i].name, DEFAULTVALUES_STR) && bufferB == json_object) {
                    // found array containing default field values for Sectors

                    bufferA = j->u.object.values[x].value->u.object.values[i].value->u.object.length;
                    bufferA = (bufferA ? bufferA : 1);

                    // Allocate memory
                    config->defaultValues[LEVEL_SECTOR] = (field_t*)malloc((bufferA + 1) * sizeof(field_t));
                    if (!config->defaultValues[LEVEL_SECTOR]) {
                        fprintf(stderr, "%s %s %s the Sector default values list", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR);
                        return 0;
                    }

                    // Copy data from JSON
                    for (uint16_t a = 0; a < bufferA; a++) {
                        // key
                        size_t key_strlength = strlen(j->u.object.values[x].value->u.object.values[i].value->u.object.values[a].name) + 1;
                        char *key = (char*)malloc(key_strlength * sizeof(char));
                        if (!key) {
                            fprintf(stderr, "%s %s %s the key field for default values of %s \n", WARNING_STR, FAILEDTO_STR, ALLOCATEFOR_STR, LINEDEF_STR);
                            exit(1);
                        }
                        memcpy(key, j->u.object.values[x].value->u.object.values[i].value->u.object.values[a].name, key_strlength);
                        config->defaultValues[LEVEL_SECTOR][a].key = key;

                        // value
                        size_t value_strlength = strlen(j->u.object.values[x].value->u.object.values[i].value->u.object.values[a].value->u.string.ptr) + 1;
                        char *value = (char*)malloc(value_strlength * sizeof(char));
                        if (!value) {
                            fprintf(stderr, "%s %s %s the value field for default values of %s \n", WARNING_STR, FAILEDTO_STR, ALLOCATEFOR_STR, LINEDEF_STR);
                            exit(1);
                        }
                        memcpy(value, j->u.object.values[x].value->u.object.values[i].value->u.object.values[a].value->u.string.ptr, value_strlength);
                        config->defaultValues[LEVEL_SECTOR][a].value = value;
                    }

                    config->defaultValues[LEVEL_SECTOR][bufferA].key = 0;
                    config->defaultValues[LEVEL_SECTOR][bufferA].value = 0;
                }
            }
        }

        //
        // THING
        //
        else if (!strncmp(j->u.object.values[x].name, THING_STR, 5) && j->u.object.values[x].value->type == json_object) {

            for (uint16_t i = 0; i < j->u.object.values[x].value->u.object.length; i++) {
                bufferB = j->u.object.values[x].value->u.object.values[i].value->type;

                if (!strcmp(j->u.object.values[x].value->u.object.values[i].name, "noAngle") && bufferB == json_array) {
                    // found array containing sector thing types that do not use angle

                    bufferA = j->u.object.values[x].value->u.object.values[i].value->u.array.length;
                    bufferA = (bufferA ? bufferA : 1);

                    // Allocate memory for the array
                    config->thingTypesNoAngle = (uint16_t*)malloc((bufferA + 1) * sizeof(uint16_t));
                    if (!config->thingTypesNoAngle) {
                        fprintf(stderr, "%s %s %s the no angle Things array", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR);
                        return 0;
                    }

                    // Copy data from JSON
                    for (uint16_t a = 0; a < bufferA; a++) {
                        config->thingTypesNoAngle[a] = j->u.object.values[x].value->u.object.values[i].value->u.array.values[a]->u.integer;
                    }

                    config->thingTypesNoAngle[bufferA] = 0;
                }

                else if (!strcmp(j->u.object.values[x].value->u.object.values[i].name, DEFAULTVALUES_STR) && bufferB == json_object) {
                    // found array containing default field values for Things

                    bufferA = j->u.object.values[x].value->u.object.values[i].value->u.object.length;
                    bufferA = (bufferA ? bufferA : 1);

                    // Allocate memory
                    config->defaultValues[LEVEL_THING] = (field_t*)malloc((bufferA + 1) * sizeof(field_t));
                    if (!config->defaultValues[LEVEL_THING]) {
                        fprintf(stderr, "%s %s %s the Thing default values list", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR);
                        return 0;
                    }

                    // Copy data from JSON
                    for (uint16_t a = 0; a < bufferA; a++) {
                        // key
                        size_t key_strlength = strlen(j->u.object.values[x].value->u.object.values[i].value->u.object.values[a].name) + 1;
                        char *key = (char*)malloc(key_strlength * sizeof(char));
                        if (!key) {
                            fprintf(stderr, "%s %s %s the key field for default values of %s \n", WARNING_STR, FAILEDTO_STR, ALLOCATEFOR_STR, LINEDEF_STR);
                            exit(1);
                        }
                        memcpy(key, j->u.object.values[x].value->u.object.values[i].value->u.object.values[a].name, key_strlength);
                        config->defaultValues[LEVEL_THING][a].key = key;

                        // value
                        size_t value_strlength = strlen(j->u.object.values[x].value->u.object.values[i].value->u.object.values[a].value->u.string.ptr) + 1;
                        char *value = (char*)malloc(value_strlength * sizeof(char));
                        if (!value) {
                            fprintf(stderr, "%s %s %s the value field for default values of %s \n", WARNING_STR, FAILEDTO_STR, ALLOCATEFOR_STR, LINEDEF_STR);
                            exit(1);
                        }
                        memcpy(value, j->u.object.values[x].value->u.object.values[i].value->u.object.values[a].value->u.string.ptr, value_strlength);
                        config->defaultValues[LEVEL_THING][a].value = value;
                    }

                    config->defaultValues[LEVEL_THING][bufferA].key = 0;
                    config->defaultValues[LEVEL_THING][bufferA].value = 0;
                }
            }
        }
    }

    return 1;
}

// Unload game config file
void CONFIG_Free(config_t* config)
{
    if (!config)
        return;

    if (config->json) {
        json_value_free(config->json);
        config->json = 0;
    }
    if (config->buffer) {
        free(config->buffer);
        config->buffer = 0;
    }
    if (config->linedefSpecialsNoTexture) {
        free(config->linedefSpecialsNoTexture);
        config->linedefSpecialsNoTexture = 0;
    }
    if (config->linedefSpecialsSlope) {
        free(config->linedefSpecialsSlope);
        config->linedefSpecialsSlope = 0;
    }
    if (config->thingTypesNoAngle) {
        free(config->thingTypesNoAngle);
        config->thingTypesNoAngle = 0;
    }

    if (config->sectorFieldsSlope) {
        for (uint16_t x = 0; config->sectorFieldsSlope[x]; x++) {
            free(config->sectorFieldsSlope[x]);
            config->sectorFieldsSlope[x] = 0;
        }
        free(config->sectorFieldsSlope);
        config->sectorFieldsSlope = 0;
    }

    for (uint16_t x = 0; x < 5; x++) {
        if (!config->defaultValues[x])
            continue;
        for (uint16_t y = 0; config->defaultValues[x][y].key; y++) {
            if (config->defaultValues[x][y].key) {
                free(config->defaultValues[x][y].key);
                config->defaultValues[x][y].key = 0;
            }
            if (config->defaultValues[x][y].value) {
                free(config->defaultValues[x][y].value);
                config->defaultValues[x][y].value = 0;
            }
        }
        free(config->defaultValues[x]);
        config->defaultValues[x] = 0;
    }

    PROGRAM_FLAGS &= ~PFLAG_CONFIGLOADED;
}
