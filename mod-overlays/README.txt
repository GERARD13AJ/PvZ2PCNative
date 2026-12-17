PVZ2 PC Native — generated resource overlays

The mod_manager.py tool creates a new folder per build in this directory.
Every overlay is a staged copy of selected mod resources plus overlay-manifest.json.
The tool refuses to overwrite an existing output folder.
The native runtime does not yet mount this staging folder automatically.
Generated overlay data is ignored by Git and should not be redistributed if it
contains proprietary content from the original game.
