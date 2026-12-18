Put the Doom IWAD data file into this directory before building.

Supported names (any one of them):

    doom1.wad        Doom shareware (4 episodes of "Knee-Deep in the Dead")
    doom.wad         Doom registered (Ultimate Doom)
    doom2.wad        Doom II
    tnt.wad          Final Doom: TNT Evilution
    plutonia.wad     Final Doom: The Plutonia Experiment
    freedoom1.wad    Freedoom Phase 1 (free)
    freedoom2.wad    Freedoom Phase 2 (free)
    heretic.wad      Heretic
    hexen.wad        Hexen

The build installs this directory into the rodata partition at
/rodata/doom (see CONFIG_LVGL_DOOM_WAD_DIR), which is where the demo looks
for the file at run time.  The file is not part of the SDK: download the
shareware doom1.wad, or use Freedoom, which is freely redistributable.
