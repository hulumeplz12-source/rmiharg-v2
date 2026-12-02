#!/bin/sh
# Build rmiharg.prx — PS4 GoldHEN PRX (Fortnite 43.10)
# Uses system clang + OpenOrbis headers + stub libs
set -e

PROJDIR="$(cd "$(dirname "$0")" && pwd)"
BUILDDIR="$PROJDIR/build"
SRCDIR="$PROJDIR/src"
INCDIR="$PROJDIR/include"
CRTDIR="$PROJDIR/crt"
STUBDIR="$PROJDIR/stub-libs"
OO_INC="/home/claude/hulumeplz12-source/rmiharg/OpenOrbis/include"
LINKER_SCRIPT="$PROJDIR/prx.x"

mkdir -p "$BUILDDIR"

TARGET="--target=x86_64-pc-freebsd12-elf"

SYSINC="-I/usr/include/x86_64-linux-gnu"

CFLAGS="$TARGET -fPIC -funwind-tables -O2 -Wall \
  -fno-exceptions -fno-rtti -std=c++17 \
  -isystem $OO_INC \
  $SYSINC \
  -iquote $INCDIR \
  -D__PS4__ -D__ORBIS__ -DNDEBUG"

CFLAGS_C="$TARGET -fPIC -funwind-tables -O2 -Wall \
  -isystem $OO_INC \
  $SYSINC \
  -iquote $INCDIR \
  -D__PS4__ -D__ORBIS__ -DNDEBUG"

LDFLAGS="-m elf_x86_64 -pie --script $LINKER_SCRIPT --eh-frame-hdr \
  -L$STUBDIR --allow-shlib-undefined"

LIBS="-lSceLibcExtra -lSceLibcInternal -lkernel"

echo "=== Building rmiharg.prx (PS4 14.02 / GoldHEN) ==="

# ---- CRT ----
echo "  [CC]  crtprx.o"
clang $CFLAGS_C -c "$CRTDIR/crtprx.c" -o "$BUILDDIR/crtprx.o"

# ---- Source files ----
SRCS="main.cpp ps4.cpp ue4.cpp menu.cpp config.cpp features.cpp"

for f in $SRCS; do
    obj=$(echo "$f" | sed 's/\.cpp$/.o/')
    echo "  [CXX] $f"
    clang++ $CFLAGS -c "$SRCDIR/$f" -o "$BUILDDIR/$obj"
done

# ---- Link ----
echo "  [LD]  rmiharg.elf"
ld.lld $LDFLAGS \
  "$BUILDDIR/crtprx.o" \
  "$BUILDDIR/main.o" \
  "$BUILDDIR/ps4.o" \
  "$BUILDDIR/ue4.o" \
  "$BUILDDIR/menu.o" \
  "$BUILDDIR/config.o" \
  "$BUILDDIR/features.o" \
  $LIBS \
  -o "$BUILDDIR/rmiharg.elf"

# ---- Patch ELF type to ET_SCE_DYNAMIC (0xFE18) for PRX ----
echo "  [PATCH] e_type → ET_SCE_DYNAMIC"
python3 -I -c "
import struct, sys
with open('$BUILDDIR/rmiharg.elf', 'r+b') as f:
    f.seek(16)  # e_type offset in ELF header
    f.write(struct.pack('<H', 0xFE18))
"

# ---- ELF → PRX (fake-signed) ----
echo "  [FSELF] rmiharg.prx"
python3 -I "$BUILDDIR/make_fself.py" \
  --paid 0x3800000000000011 \
  --ptype npdrm_dynlib \
  "$BUILDDIR/rmiharg.elf" \
  "$BUILDDIR/rmiharg.prx"

echo "=== Done ==="
ls -la "$BUILDDIR/rmiharg.prx"
