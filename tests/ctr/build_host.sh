#!/bin/bash
# build_host.sh - the desktop driver (native/drive.c) on the 3DS's core (native/ctr/gbacore3ds.c, widefast.inc) -> ~/aos-work/ctr/host/drive3ds, for wide_same.py.
# Uses the mGBA library the desktop driver was built with (native/Makefile, TARGET=host).
set -e
R=$(cd "$(dirname "$0")/../.." && pwd); N=$R/native; O=$HOME/aos-work/ctr/host; M=${MGBA:-$HOME/src/mgba-aos}; LIB=${HOSTLIB:-$HOME/.cache/aos-dual-build/out/host/libmgba.a}; mkdir -p "$O/o"
DEFS="-DCOLOR_16_BIT -DCOLOR_5_6_5 -DDISABLE_THREADING -DENABLE_DIRECTORIES -DENABLE_VFS -DENABLE_VFS_FD -DHAVE_FREELOCALE -DHAVE_FUTIMENS -DHAVE_LOCALE -DHAVE_LOCALTIME_R -DHAVE_NEWLOCALE -DHAVE_PTHREAD_CREATE
 -DHAVE_REALPATH -DHAVE_SETLOCALE -DHAVE_STRDUP -DHAVE_STRLCPY -DHAVE_STRNDUP -DHAVE_USELOCALE -DHAVE_VASPRINTF -DMGBA_STANDALONE -DMINIMAL_CORE=2 -DM_CORE_GB -DM_CORE_GBA -DM_PI=3.14159265358979323846 -DUSE_PTHREADS
 -D_GNU_SOURCE -D__LIBRETRO__ -DNDEBUG -DGBX_TRACE -DWIDE_FAST -DFAST_CORE"
INC=(-I"$N/mgba_include" -I"$N/ctr" -I"$N" -I"$M/src" -I"$M/include" -I"$M/src/platform/libretro")
cp "$LIB" "$O/libmgba.a"; pids=()
for f in ctr/gbacore3ds drive extract titlemusic rewind aoswide aoswatch; do clang -O2 -g ${SAN:-} $DEFS "${INC[@]}" -fwrapv -std=gnu11 -Wno-everything -c "$N/$f.c" -o "$O/o/$(basename $f).o" & pids+=($!); done
for f in armfast dmafast; do clang -O2 -g ${SAN:-} $DEFS "${INC[@]}" -fwrapv -std=gnu11 -Wno-everything -c "$N/ctr/$f.c" -o "$O/o/$f.o" & pids+=($!); done
for p in "${pids[@]}"; do wait $p; done
clang ${SAN:-} "$O"/o/{gbacore3ds,drive,extract,titlemusic,rewind,aoswide,aoswatch,armfast,dmafast}.o "$O/libmgba.a" -lm -lpthread -o "$O/drive3ds"; echo "built $O/drive3ds"
