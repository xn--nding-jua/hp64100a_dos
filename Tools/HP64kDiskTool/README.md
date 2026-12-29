# HPITool

A file manager for HP 64100A system images, with an interface similar to 7-Zip. Simply launch `HPITool.exe` and drag an image file into the window; no installation is required (compatible with Windows 10/11, which includes the .NET Framework 4). The command-line utility `hpi.exe` offers the same functionality.

## Supported Image Types

| Content | File Extensions | Read | Modify |
|---|---|---|---|
| DOS/64 on HP 7945 (FAT16) | `.hpi` `.img` | Yes | Yes |
| DOS/64 on 8" HP 9895A floppy disk (FAT12) | `.hpi` `.img` | Yes | Yes |
| DOS/64 on 5¼" floppy disk (FAT12) | `.img` `.imd` `.d88` | Yes | Yes |
| Original HP 64000 floppy disks | `.td0` `.imd` `.d88` `.img` | Yes | No |
| Original HP 64000 hard disk images | `.hpi` | Untested | No |

The format is determined by the file content, not the extension. TeleDisk (`.td0`) files are always write-protected; they can be converted into `.img`, `.imd`, or `.d88` formats.

## Usage

| Action | Key | Mouse |
|---|---|---|
| Add | Insert | Drag and drop files or folders from Explorer |
| Extract | F5 | Drag and drop into Explorer |
| Move | F6 | Drag and drop onto a folder in the list |
| Rename | F2 | |
| Delete | Delete | |
| New Folder | F7 | |
| View, Open Folder | Enter | Double-click |
| Edit with Notepad | F4 | Right-click |
| Go back a folder | Backspace | Icon to the left of the address bar |

- **Editing:** Save in Notepad and return to HPITool; you will then be prompted to update the file within the image.
- **Opening an image:** Dragging a single image file into the window will open it. To add a file to an already open image, use the *Add* function.
- **Filenames:** DOS/64 supports only an 8+3 character format. Longer names will be truncated and displayed in their shortened form.
- **New image:** Can be empty or bootable. For a bootable image, the system is copied from an existing DOS/64 image; programs from the `BIN` directory can then be added.
- **Original HP files:** On a PC, these are named `Name_User.type`. `source` and `listing` files are extracted as readable text; this feature can be disabled under *Tools*.

## Protection Against Data Loss

- Changes are written to the image immediately; there is no "Save" command and no "Undo" function.
- Before the first modification, an `IMAGE.bak` file is created. An existing `.bak` file is never overwritten; it always represents the state prior to the very first change. This feature can be disabled under *Tools*.
- Every operation is performed and verified in memory before being written to the disk. If an operation fails (e.g., due to insufficient space), the image remains unchanged.
- Images with a corrupted file system are opened in read-only mode.
- Do not edit an image while it is being used by HPDISK, HPDrive, or MAME. HPITool will only detect changes made by other programs up until the moment it performs its own write operation. ## Command Line

```
hpi ls IMAGE [FOLDER]
hpi get IMAGE PATH... [-o DESTINATION] [-raw]      PATH * = all
hpi put IMAGE FILE... [-d FOLDER]          replaces existing files without prompting
hpi mv IMAGE FROM TO
hpi md IMAGE FOLDER
hpi del IMAGE PATH... [-f]                  without prompting
hpi check IMAGE
hpi new hd|fd|fd8 IMAGE [-sys TEMPLATE]
hpi convert IMAGE NEW
```

`-nobak` suppresses the creation of a backup.

## Building and Testing

`build.cmd` uses the C# compiler included with Windows. `python tests\run_tests.py [start value] [test ...]` compares the output against an independent reference—`C:\Claude\HP64100A\OS\tools\mkimg.py`—takes approximately 20 seconds to run, and operates exclusively on copies.

| File | Content |
|---|---|
| `src\image.cs` | Container formats |
| `src\fs.cs` | DOS/64 and HP 64000 file systems (includes a description of the original format) |
| `src\gui.cs`, `src\cli.cs` | Window interface, command line |