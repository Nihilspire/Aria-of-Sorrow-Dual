# Aria of Sorrow Dual: credits

Copyright (C) 2026 Nihilspire

Aria of Sorrow Dual is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version. It comes with no warranty. The parts named below are other people's work, and each keeps its own licence. In the source, `LICENSE` is the app's own and the others are in `app/assets/licenses`; the app's APK has them all in `assets/licenses`.

**Emulator core: mGBA** by Vicki Pfau (endrift) and contributors, libretro port (https://github.com/libretro/mgba @ `7a12d6d`), Mozilla Public License 2.0. The app builds it from source with the changes in `native/mgba-dual.patch`. The licence text is in `app/assets/licenses/mGBA-MPL-2.0.txt`. Built with it, their notices in `others.txt`: **inih** by Ben Hoyt (BSD, 3 clauses) and **libretro.h** by the RetroArch team (MIT).

**RetroAchievements** (softcore only): **rcheevos** 12.3.0 by the RetroAchievements team (https://github.com/RetroAchievements/rcheevos), MIT, in `native/rcheevos`. The licence text is in `app/assets/licenses/rcheevos-MIT.txt`. It holds an MD5 by L. Peter Deutsch (zlib licence, in `others.txt`). Not affiliated with RetroAchievements.org.

**SeedlessDS** by SapphireRhodonite (https://github.com/SapphireRhodonite/SeedlessDS), GNU General Public License, version 3 or later: `native/ra.c`, this project's side of RetroAchievements, goes back to its `ra_client.c`. It is built into the app, so the whole app has the same licence (`LICENSE`).

**OpenJDK's** `jni.h` and `jni_md.h` (`tools/include`), GPL version 2 with the Classpath exception: only used to build the app. A few arithmetic routines of LLVM's compiler-rt (Apache 2.0 with LLVM's exceptions) are linked into the app's library.

**The New 3DS version** (`native/ctr`) is built with devkitARM and links libctru and citro3d (zlib licence, https://github.com/devkitPro), libcurl (curl licence), mbedTLS (Apache-2.0), libpng and zlib (their own licences). None of their source is in this repository. `native/ctr/cacert.inc` holds root certificates from Mozilla's list (MPL-2.0).

**Data formats and addresses,** all then checked against the game:

- **DSVEdit** by LagoLunatic (MIT, https://github.com/LagoLunatic/DSVEdit): the enemy table's layout and other data formats were first read about there.
- **RetroAchievements' code notes:** many RAM addresses.

**Nothing from the game ships.** The player supplies their own *Castlevania: Aria of Sorrow* (USA) ROM.

*Castlevania* is a trademark of Konami. This project isn't affiliated with or endorsed by Konami or Nintendo.
