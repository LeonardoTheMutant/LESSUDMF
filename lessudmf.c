//"Less UDMF"
// A tool to optimize the maps in UDMF
// Code by LeonardoTheMutant

// Changes in version 4.4:
//     - Added Sector flat texture removal from non-visible surfaces
//     - Updated the non-visible Wall Texture removal
//     - Optimizations in the linedef->sidedef->sector lookups

// TODO:
// - Remove the texture parameter values if the texture itself is not applied
// - Better slope detection: See how exactly lines create line-based slopes

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "strings.h"
#include "lessudmf.h"
#include "config.h"
#include "block.h"
#include "map.h"

char* namespaceValue;
uint8_t gameEngine;
uint8_t gameEngine_last = UINT8_MAX;

static FILE* inputWAD;
static FILE* outputWAD;
static char outputFilePath[UINT8_MAX] = "./output.wad";
struct stat filestatus;

uint32_t bufferA = 0; // multipurpose
uint32_t bufferB = 0; // multipurpose
static uint32_t OUTPUT_SIZE = 0;
char buffer_str[0x400];
static char* OUTPUT_BUFFER;
static char* LUMP_BUFFER;

static uint32_t WAD_LumpsAmount;
static uint32_t WAD_DirectoryAddress;
static lump_t* lumps; // array of lumps loaded from the Input Wad

enum pflags PROGRAM_FLAGS = 0;

const char DIRTABLE_STR[] = "\nID   ADRESS     SIZE     NAME";
const char ERROR_STR[] = "ERROR:";
const char WARNING_STR[] = "WARNING:";
const char TEXTMAP_STR[] = "TEXTMAP";
const char UDMF_STR[] = "UDMF";
const char WAD_STR[] = "WAD";
const char DONE_STR[] = "Done";
const char INPUT_STR[] = "Input";
const char OUTPUT_STR[] = "Output";
const char NAMESPACE_STR[] = "namespace";
const char VERTEX_STR[] = "vertex";
const char LINEDEF_STR[] = "linedef";
const char SIDEDEF_STR[] = "sidedef";
const char SECTOR_STR[] = "sector";
const char THING_STR[] = "thing";
const char SIDEFRONT_STR[] = "sidefront";
const char SIDEBACK_STR[] = "sideback";
const char SPECIAL_STR[] = "special";
const char ZFLOOR_STR[] = "zfloor";
const char ZCEILING_STR[] = "zceiling";
const char TWOSIDED_STR[] = "twosided";
const char FLOORHEIGHT_STR[] = "heightfloor";
const char CEILINGHEIGHT_STR[] = "heightceiling";
const char TEXTURETOP_STR[] = "texturetop";
const char TEXTUREBOTTOM_STR[] = "texturebottom";
const char TEXTUREMIDDLE_STR[] = "texturemiddle";
const char TEXTUREFLOOR_STR[] = "texturefloor";
const char TEXTURECEILING_STR[] = "textureceiling";
const char F_SKY1_STR[] = "\"F_SKY1\"";
const char DEFAULTVALUES_STR[] = "defaultValues";
const char FAILEDTO_STR[] = "Failed to";
const char NOTFOUND_STR[] = "not found";
const char ALLOCATEFOR_STR[] = "allocate memory for";
const char CONFIGFILE_STR[] = "Config File";
const char BYTES_STR[] = "bytes";

// Config files
const char* configFiles[] = {
    0, // ENGINE_UNKNOWN, custom config filepath goes there
    "DOOM.JSON", // ENGINE_DOOM
    "HERETIC.JSON", // ENGINE_HERETIC
    "HEXEN.JSON", // ENGINE_HEXEN
    "STRIFE.JSON", // ENGINE_STRIFE
    "ZDOOM.JSON", // ENGINE_ZDOOM
    "SRB2.JSON" // ENGINE_SRB2
};

// Remove trailing zeros from float values
const char* FLOAT_TrimValue(char* str)
{
    char* dot = strchr(str, '.');
    if (!dot)
        return str;
    char* end = str + strlen(str) - 1;
    while (end > dot && *end == '0')
        end--;
    if (end == dot && *end == '.')
        *end = 0;
    else
        *(end + 1) = 0;

    return str;
}

//
// MAIN
//
int main(int argc, char* argv[])
{
    puts("LESSUDMF v5.0 by LeonardoTheMutant\n");

    if (argc < 2) {
        printf("%s <%s.%s> [-o <%s.%s>] ...\n", argv[0], INPUT_STR, WAD_STR, OUTPUT_STR, WAD_STR);
        printf("Optimize the %s maps data in %s\n", UDMF_STR, WAD_STR);
        printf("\t-o <%s.%s>\tOutput to the file. If not given, the output will be written to %s\n", OUTPUT_STR, WAD_STR, outputFilePath);
        puts("\t-c <config.json>\tLoad custom game engine configuration");
        puts("\nAdditional optimizations:");
        puts("Please note that the tool treats the geometry of the map as static. It ignores elements that may be dynamic during gameplay, such as changes in sector heights");
        puts("\t-rlt,\t\tRemove line textures that are hidden by sector height differences");
        puts("\t-rslt\t\tRemove line textures from special linedefs");
        puts("\t-rsf\t\tRemove sector flat textures that are hidden by sector height differences");
        puts("\t-msec\t\tMerge sectors that are identical");
        puts("\t-mside\t\tMerge sidedefs that are identical");
        puts("\t-rai\t\tRemove angle information from things that are known to be angle-independent");
        puts("\t-rdv\t\tRemove UDMF fields that are set to default values");
        puts("\n\t-a\tDo all optimizations. Not recommended unless you know what you are doing");
        puts("\nAlways make sure to have a copy of the old file - new file can have corruptions!");
        return 0;
    }

    // parse args
    for (int i = 1; i < argc; i++) {
        if (argv[i][0] == '-'){
            // parsing flags
            if (strlen(argv[i]) < 2) continue;

            const char *param = &argv[i][1];
            if (!strcmp(param, "o") && (i + 1 < argc))
                strncpy(outputFilePath, argv[++i], sizeof(outputFilePath) - 1); // output file
            else if (!strcmp(param, "c") && i + 1 < argc) { // custom game configuration
                configFiles[ENGINE_UNKNOWN] = argv[++i]; // argv strings live until program exit, so no copy is needed
                PROGRAM_FLAGS |= PFLAG_CUSTOMCONFIG; //"Using custom config file"
            } else if (!strcmp(param, "rlt"))
                PROGRAM_FLAGS |= PFLAG_REMOVETEXTURE; // "Remove hidden line textures"
            else if (!strcmp(param, "rslt"))
                PROGRAM_FLAGS |= PFLAG_REMOVETEXTURE_SPEC; // "Remove line textures from special linedefs"
            else if (!strcmp(param, "rsf"))
                PROGRAM_FLAGS |= PFLAG_REMOVEFLATS; // "Remove hidden flat textures"
            else if (!strcmp(param, "msec"))
                PROGRAM_FLAGS |= PFLAG_MERGESECTORS; // "Merge sectors"
            else if (!strcmp(param, "mside"))
                PROGRAM_FLAGS |= PFLAG_MERGESIDEDEFS; // "Merge sidedefs"
            else if (!strcmp(param, "rai"))
                PROGRAM_FLAGS |= PFLAG_FACETHINGSEAST; // "Make no-angle things face east"
            else if (!strcmp(param, "rdv"))
                PROGRAM_FLAGS |= PFLAG_REMOVEDEFAULTS; // "Remove defaults"
            else if (!strcmp(param, "a"))
                PROGRAM_FLAGS |= PFLAG_REMOVETEXTURE|PFLAG_REMOVETEXTURE_SPEC|PFLAG_REMOVEFLATS|PFLAG_MERGESECTORS|PFLAG_MERGESIDEDEFS|PFLAG_FACETHINGSEAST|PFLAG_REMOVEDEFAULTS;
            else
                printf("Unknown parameter: -%s\n", param);
        } else {
            // argument must be a filepath of the input
            strncpy(buffer_str, argv[i], sizeof(buffer_str) - 1);
        }
    }

    if (stat(buffer_str, &filestatus)) {
        fprintf(stderr, "%s %s file \"%s\" %s\n", ERROR_STR, INPUT_STR, buffer_str, NOTFOUND_STR);
        return 1;
    }

    OUTPUT_BUFFER = (char*)malloc(filestatus.st_size * sizeof(char));

    inputWAD = fopen(buffer_str, "rb");
    if (!inputWAD) {
        fprintf(stderr, "%s %s to open %s %s (%s)\n", ERROR_STR, FAILEDTO_STR, INPUT_STR, WAD_STR, buffer_str);
        return 1;
    }

    memset(buffer_str, 0, sizeof(buffer_str));

    // Read the WAD type
    fread(buffer_str, 1, 4, inputWAD);
    if (strncmp(buffer_str + 1, WAD_STR, 3)) {
        fprintf(stderr, "%s %s Bad %s %s header\n", ERROR_STR, ERROR_STR, INPUT_STR, WAD_STR);
        fclose(inputWAD);
        inputWAD = 0;
        return 1;
    }
    memcpy(OUTPUT_BUFFER, buffer_str, 4);
    OUTPUT_SIZE += 4;

    // Get the amount of lumps in WAD and allocate the space for them
    fread(&WAD_LumpsAmount, 4, 1, inputWAD);
    memcpy(OUTPUT_BUFFER + OUTPUT_SIZE, &WAD_LumpsAmount, 4);
    OUTPUT_SIZE += 4;
    lumps = (lump_t*)malloc(sizeof(lump_t) * WAD_LumpsAmount);
    if (!lumps) {
        fprintf(stderr, "%s %s %s the %s lumps buffer", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR, WAD_STR);
        fclose(inputWAD);
        inputWAD = 0;
        return 1;
    }

    // Get Directory Table address
    fread(&WAD_DirectoryAddress, 4, 1, inputWAD);

    // Ignore the Directory Table address in the Output WAD for now, we'll correct it at the end
    OUTPUT_SIZE += 4;

    // Seek to dir table, read it
    fseek(inputWAD, WAD_DirectoryAddress, SEEK_SET);
    printf("Directory Table of the %s %s:", INPUT_STR, WAD_STR);
    puts(DIRTABLE_STR);
    for (uint16_t i = 0; i < WAD_LumpsAmount; i++) {
        fread(&lumps[i].address, 4, 1, inputWAD);
        fread(&lumps[i].size, 4, 1, inputWAD);
        fread(lumps[i].name, 8, 1, inputWAD);
        printf("%2d %8d %8d %8s\n", i, lumps[i].address, lumps[i].size, lumps[i].name);
    }
    printf("Filesize: %ld %s\n", filestatus.st_size, BYTES_STR);
    memset(&filestatus, 0, sizeof(filestatus));

    // Copy/modify lumps
    fseek(inputWAD, 0x0C, SEEK_SET); // Jump back to the actuall lump data
    for (uint16_t i = 0; i < WAD_LumpsAmount; i++) {
        // Set new lump address
        lumps[i].address = OUTPUT_SIZE;
        if (strncmp(lumps[i].name, TEXTMAP_STR, 7)) {
            // Lump is not TEXTMAP, copy the lump contents to the Output WAD unmodified
            if (lumps[i].size > 0) {
                LUMP_BUFFER = (char*)malloc(lumps[i].size);
                fread(LUMP_BUFFER, lumps[i].size, 1, inputWAD);
                memcpy(OUTPUT_BUFFER + OUTPUT_SIZE, LUMP_BUFFER, lumps[i].size);
                OUTPUT_SIZE += lumps[i].size;
                free(LUMP_BUFFER);
            }
        } else {
            //---------- Modify TEXTMAP ----------
            printf("\n* Working on %s of %s *\n", TEXTMAP_STR, lumps[i - 1].name);

            // Copy TEXTMAP to memory
            LUMP_BUFFER = (char*)malloc(lumps[i].size + 1);
            fread(LUMP_BUFFER, lumps[i].size, 1, inputWAD);
            LUMP_BUFFER[lumps[i].size] = '\0';

            // Free old blocks if any
            for (uint32_t b = 0; b < blockCount; b++) {
                for (size_t p = 0; p < blocks[b].fieldsCount; p++) {
                    free(blocks[b].fields[p].key);
                    free(blocks[b].fields[p].value);
                }
                free(blocks[b].fields);
            }
            free(blocks);
            blocks = 0;
            blockCount = 0;

            // Parse the TEXTMAP into data blocks for the program
            TEXTMAP_Parse(LUMP_BUFFER);
            printf("Loaded the map data, %s is \"%s\"\n", NAMESPACE_STR, namespaceValue);
            free(LUMP_BUFFER); // Unload the lump because we no longer need the original data

            // Load the configuration file for the specified game engine so the program knows better what to optimize
            if (gameEngine == gameEngine_last)
                goto skip_config_load;
            if (stat(configFiles[gameEngine], &filestatus)) {
                fprintf(stderr, "%s %s \"%s\" %s\n", WARNING_STR, CONFIGFILE_STR, configFiles[gameEngine], NOTFOUND_STR);
            } else {
                if (PROGRAM_FLAGS & PFLAG_CONFIGLOADED)
                    CONFIG_Free(&config);
                if (configFiles[ENGINE_UNKNOWN])
                    puts("! Using custom game configuration !");
                config.flags = 0;

                // Try to load the file itself
                config.filesize = filestatus.st_size;

                config.buffer = (char*)malloc(config.filesize + 1);
                if (!config.buffer) {
                    fprintf(stderr, "%s %s %s the %s (%u %s)\n", ERROR_STR, FAILEDTO_STR, ALLOCATEFOR_STR, CONFIGFILE_STR, config.filesize + 1, BYTES_STR);
                    goto skip_config_load;
                }

                configFile = fopen(configFiles[gameEngine], "rb");
                if (!configFile) {
                    fprintf(stderr, "%s %s open the \"%s\" %s\n", ERROR_STR, FAILEDTO_STR, configFiles[gameEngine], CONFIGFILE_STR);
                    free(config.buffer);
                    config.buffer = 0;
                    goto skip_config_load;
                }

                fread(config.buffer, config.filesize, 1, configFile);
                config.buffer[config.filesize] = 0;
                fclose(configFile);

                config.json = json_parse(config.buffer, config.filesize);
                if (!config.json) {
                    fprintf(stderr, "%s %s parse JSON data from the %s\n", ERROR_STR, FAILEDTO_STR, CONFIGFILE_STR);
                    free(config.buffer);
                    config.buffer = 0;
                    goto skip_config_load;
                }

                if (!CONFIG_Parse(&config)) {
                    fprintf(stderr, "%s %s parse the %s, program will not do deep level optimization\n", ERROR_STR, FAILEDTO_STR, CONFIGFILE_STR);
                    CONFIG_Free(&config);
                    memset(&config, 0, sizeof(config));
                    goto skip_config_load;
                }

                PROGRAM_FLAGS |= PFLAG_CONFIGLOADED;
            }

        skip_config_load:
            TEXTMAP_BuildReferences();

            if (PROGRAM_FLAGS & PFLAG_REMOVEFLATS)
                MAP_RemoveUnseenFlatTextures();

            if (PROGRAM_FLAGS & PFLAG_REMOVETEXTURE)
                MAP_RemoveUnseenSideTextures();

            if (PROGRAM_FLAGS & PFLAG_CONFIGLOADED) {
                if (PROGRAM_FLAGS & PFLAG_REMOVEDEFAULTS)
                    MAP_RemoveFieldsWithDefaults();

                if (PROGRAM_FLAGS & PFLAG_REMOVETEXTURE_SPEC)
                    MAP_RemoveSpecialLineTextures();

                if (PROGRAM_FLAGS & PFLAG_MERGESECTORS)
                    MAP_MergeSectors();

                if (PROGRAM_FLAGS & PFLAG_MERGESIDEDEFS)
                    MAP_MergeSidedefs();

                if (PROGRAM_FLAGS & PFLAG_FACETHINGSEAST)
                    MAP_RemoveAngleFromThings();
            }

            LUMP_BUFFER = TEXTMAP_Generate(); // Write new lump to the buffer
            lumps[i].size = strlen(LUMP_BUFFER);

            // Write the new TEXTMAP to the Output WAD
            memcpy(OUTPUT_BUFFER + OUTPUT_SIZE, LUMP_BUFFER, lumps[i].size);
            OUTPUT_SIZE += lumps[i].size;
            printf("* Wrote the modified %s data of %s to the %s *\n", TEXTMAP_STR, lumps[i - 1].name, OUTPUT_STR);

            free(LUMP_BUFFER);
            gameEngine_last = gameEngine;
        }
    }

    if (PROGRAM_FLAGS & PFLAG_CONFIGLOADED)
        CONFIG_Free(&config);

    // Write the correct Directory Table address
    memcpy(OUTPUT_BUFFER + 8, &OUTPUT_SIZE, 4);

    // Write the new Directory Table
    printf("\nDirectory Table of the %s %s:", OUTPUT_STR, WAD_STR);
    puts(DIRTABLE_STR);
    for (uint16_t i = 0; i < WAD_LumpsAmount; i++) {
        printf("%2d %8d %8d %8s\n", i, lumps[i].address, lumps[i].size, lumps[i].name);
        memcpy(OUTPUT_BUFFER + OUTPUT_SIZE, &lumps[i].address, 4);
        OUTPUT_SIZE += 4;
        memcpy(OUTPUT_BUFFER + OUTPUT_SIZE, &lumps[i].size, 4);
        OUTPUT_SIZE += 4;
        memcpy(OUTPUT_BUFFER + OUTPUT_SIZE, lumps[i].name, 8);
        OUTPUT_SIZE += 8;
    }
    printf("Filesize: %d %s\n", OUTPUT_SIZE, BYTES_STR);

    outputWAD = fopen(outputFilePath, "wb");
    if (!outputWAD) {
        fprintf(stderr, "%s %s open %s %s (%s)\n", ERROR_STR, FAILEDTO_STR, OUTPUT_STR, WAD_STR, outputFilePath);
        fclose(inputWAD);
        inputWAD = 0;
        fclose(outputWAD);
        return 1;
    }

    fwrite(OUTPUT_BUFFER, OUTPUT_SIZE, 1, outputWAD);

    fclose(inputWAD);
    inputWAD = 0;
    fclose(outputWAD);
    outputWAD = 0;
    free(lumps);

    printf("\n\"%s\" is ready. Make sure to check the contents of the %s for corruptions!\n", outputFilePath, WAD_STR);
    return 0;
}
