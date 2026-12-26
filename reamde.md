# LESSUDMF
A tool to optimize UDMF maps data in WAD files

## Capabilities
- Cleanup the TEXTMAP lump inside WAD from comments, whitespaces and newlines
- Remove textures from linedefs with special types that do not require textures to function
- Remove wall textures from sides that are not visible because of the sector heights difference
- Remove flat textures from sectors that are hidden by sector heights difference
- Merge identical sectors in maps so the sector duplicates are removed
- Merge identical sidedefs together
- Remove angle information from things which are known to be angle-independent (no-angle)
- Remove UDMF fields from TEXTMAP which are set to default values

## Disclamer
***This tool is not 100% perfect. I highly recommend having a backup copy of your map that you can always return to in case the tool messes up.***

## How to use
For a simple TEXTMAP lump cleanup, just run your map through the program with no additional parameters (`./lessudmf <input.wad>` or drag&drop WAD on the executable).
For more advanced map optimizations see the command line parameters. But do note that **the tool treats the geometry of the map as static. It ignores elements that may be dynamic during gameplay, such as changes in sector heights**

## Command line parameters
- `-o <file.wad>` - Output to the file. If not given, an `./OUTPUT.WAD` file will be created instead.
- `-c <config.json>` - Load a custom game engine configuration file, instead of the default ones (depending on the detected game engine for map).
- `-rlt` - Remove line textures that are hidden by sector height differences.
- `-rslt` - Remove line textures from special linedefs.
- `-rsf` - Remove sector flat textures that are hidden by sector height differences
- `-msec` - Merge sectors that are identical
- `-mside` - Merge sidedefs that are identical (Your map editor may silently recreate sidedefs once you open the processed map)
- `-rai` - Remove angle information from things that are known to be angle-independent (no-angle)
- `-rdv` - Remove UDMF fields that are set to default values (Namespace dependent)
- `-a` - Do all mentioned optimizations. Not recommended unless you really know what you are doing

## Compiling
Simply compile the source code file using GNU's `make` and the program is ready to be used. Tested with `gcc` and `tcc` compilers on Linux (I no longer work on Windows so can't personally test there).

## Game engine compatibility
UDMF is meant to be universal, so is this tool. You can throw WAD files with any levels for any game and the map data will get optimized.

***As of now, some of the additional optimization steps are only available to Sonic Robo Blast 2 maps due to the lack of config files for other engines.***
I personally work with SRB2 a lot, so I only made a config file for this game only.
You can contribute to the program by writing configuratioi files for other game engines
