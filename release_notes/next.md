(Notes for the next release: rename this file to its version.)

## Fixed

- **pex decompile into a folder, two scripts with one name:** when two files declared the same script (a renamed backup next to the original, say), both were written to one .psc at the same time, so one was lost, and now and then the file held a mix of both. Now every script gets its own file. The .pex file that carries the script's name gets `<Name>.psc`; if none does, the first by file name gets it. The others are named after their own .pex file, and a warning names both. This was in all earlier versions.

## Changed

- **pex decompile into a folder, copies with the same file name:** still writes one of them (a loose file beats an archive's copy, a later one an earlier one), but now says how many copies it left out and names the first ten.
- **Folders are read in the same order on every system:** by name, as on Windows. On Linux and macOS the order was the file system's, which could decide which of two loose copies was used.
