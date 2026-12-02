# RMiHARG — PS4 build via OpenOrbis SDK
# Requires: OpenOrbis toolchain (clang cross-compiler for x86_64-scei-ps4)
#
# Set OO_PS4_TOOLCHAIN to your OpenOrbis install path, e.g.:
#   export OO_PS4_TOOLCHAIN=/opt/OpenOrbis

ifndef OO_PS4_TOOLCHAIN
$(error OO_PS4_TOOLCHAIN not set — point it at your OpenOrbis install)
endif

TARGET   := rmiharg.prx
ELF      := rmiharg.elf
OELF     := rmiharg.oelf

CC       := $(OO_PS4_TOOLCHAIN)/bin/linux/clang
CXX      := $(OO_PS4_TOOLCHAIN)/bin/linux/clang++
LD       := $(OO_PS4_TOOLCHAIN)/bin/linux/clang++
CREATE   := $(OO_PS4_TOOLCHAIN)/bin/linux/create-fself

SYSROOT  := $(OO_PS4_TOOLCHAIN)/target
INCLUDES := -I$(SYSROOT)/include -Iinclude
LIBDIRS  := -L$(SYSROOT)/lib

CFLAGS   := --target=x86_64-scei-ps4 \
            -isysroot $(SYSROOT) \
            $(INCLUDES) \
            -fPIC -fno-exceptions -fno-rtti \
            -O2 -Wall -Wno-unused-function \
            -D__PS4__ -D__ORBIS__

CXXFLAGS := $(CFLAGS) -std=c++17

LDFLAGS  := --target=x86_64-scei-ps4 \
            -isysroot $(SYSROOT) \
            $(LIBDIRS) \
            -shared -fPIC \
            -lkernel -lc -lScePad -lSceNet -lSceHttp

SRCS     := src/ps4.cpp \
            src/ue4.cpp \
            src/config.cpp \
            src/menu.cpp \
            src/features.cpp \
            src/main.cpp

OBJS     := $(SRCS:.cpp=.o)

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OELF)
	$(CREATE) --in $< --out $@ --lib $(ELF) --paid 0x3800000000000011

$(OELF): $(ELF)
	$(CREATE) --in $< --out $@ --lib $<

$(ELF): $(OBJS)
	$(LD) $(LDFLAGS) -o $@ $^

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(ELF) $(OELF) $(TARGET)
