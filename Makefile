#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------

ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules

#---------------------------------------------------------------------------------
# TARGET is the name of the output
# BUILD is the directory where object files & intermediate files will be placed
# SOURCES is a list of directories containing source code
# DATA is a list of directories containing data files
# INCLUDES is a list of directories containing header files
# GRAPHICS is a list of directories containing graphics files
# GFXBUILD is the directory where converted graphics files will be placed
#   If set to $(BUILD), it will statically link in the converted
#   files as if they were data files.
#
# NO_SMDH: if set to anything, no SMDH file is generated.
# ROMFS is the directory which contains the RomFS, relative to the Makefile (Optional)
# APP_TITLE is the name of the app stored in the SMDH file (Optional)
# APP_DESCRIPTION is the description of the app stored in the SMDH file (Optional)
# APP_AUTHOR is the author of the app stored in the SMDH file (Optional)
# ICON is the filename of the icon (.png), relative to the project folder.
#   If not set, it attempts to use one of the following (in this order):
#     - <Project name>.png
#     - icon.png
#     - <libctru folder>/default_icon.png
#---------------------------------------------------------------------------------
TARGET		:=	MinersHaven3D
# 3D beta: this folder's name has a space in it ("3D MinersHaven"), and make
# splits paths on spaces. So everything below uses paths relative to the
# folder (or to build/), never $(CURDIR).
BUILD		:=	build
SOURCES		:=	source
DATA		:=	data
INCLUDES	:=	include
GRAPHICS	:=	gfx
GFXBUILD	:=	$(BUILD)
APP_TITLE   :=  Miner's Haven 3D
# APP_VERSION is the ONE place to bump the version: it feeds the app
# description, the title-screen corner text and the CIA version.
APP_VER_MAJOR := 1
APP_VER_MINOR := 8
APP_VER_MICRO := 3
APP_VERSION := V$(APP_VER_MAJOR).$(APP_VER_MINOR).$(APP_VER_MICRO)
# The number the 3DS itself compares (written into the .cia by assets/tools/cia_version.py,
# because makerom loses the middle part: V1.8.0 was packed as 1.0.0).
TITLE_VER := $(shell expr $(APP_VER_MAJOR) \* 1024 + $(APP_VER_MINOR) \* 16 + $(APP_VER_MICRO))
APP_DESCRIPTION := 3D version of Miner's Haven, a game where cave out floors inside a cave and sell ores for money. $(APP_VERSION)
APP_AUTHOR  := CB Games Studio
ICON        := assets/icon.png
# CIA only (used by "make cia"): HOME Menu banner image and its jingle
BANNER_IMAGE := assets/banner.png
BANNER_AUDIO := assets/banner_jingle.wav
RSF          := $(TARGET).rsf
# Debug cheat menu: on for plain "make" (the debug .3dsx). "make cia" ignores
# this and always builds with 0 in its own folder (build-release), see below.
DEBUG_CHEATS ?= 1
#ROMFS		:=	romfs
#GFXBUILD	:=	$(ROMFS)/gfx

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------
ARCH	:=	-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft

CFLAGS	:=	-g -Wall -O2 -mword-relocations \
			-ffunction-sections \
			$(ARCH)

CFLAGS	+=	$(INCLUDE) -D__3DS__ -DAPP_VERSION_STR=\"$(APP_VERSION)\" -DDEBUG_CHEATS=$(DEBUG_CHEATS)

# make cia UPD_TEST=1 (with a low APP_VER_* and TITLE_VER): a build that can update to V1.8.0,
# to try the updater before a newer release exists. Never for a release.
ifneq ($(strip $(UPD_TEST)),)
CFLAGS	+=	-DUPD_TEST
endif

CXXFLAGS	:= $(CFLAGS) -fno-rtti -fno-exceptions -std=gnu++11

ASFLAGS	:=	-g $(ARCH)
LDFLAGS	=	-specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)

# curl, mbedtls, jansson, zlib: in-game updates (devkitPro packages 3ds-curl 3ds-mbedtls 3ds-jansson 3ds-zlib)
LIBS	:= -lcurl -lmbedtls -lmbedx509 -lmbedcrypto -lz -ljansson -lcitro2d -lcitro3d -lctru -lm

#---------------------------------------------------------------------------------
# list of directories containing libraries, this must be the top level containing
# include and lib
#---------------------------------------------------------------------------------
LIBDIRS	:= $(CTRULIB) $(PORTLIBS)


#---------------------------------------------------------------------------------
# no real need to edit anything past this point unless you need to add additional
# rules for different file extensions
#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(lastword $(subst /, ,$(CURDIR))))
#---------------------------------------------------------------------------------

export OUTPUT	:=	../$(TARGET)
export TOPDIR	:=	$(CURDIR)

export VPATH	:=	$(foreach dir,$(SOURCES),../$(dir)) \
			$(foreach dir,$(GRAPHICS),../$(dir)) \
			$(foreach dir,$(DATA),../$(dir))

export DEPSDIR	:=	.

CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
PICAFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.v.pica)))
SHLISTFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.shlist)))
GFXFILES	:=	$(foreach dir,$(GRAPHICS),$(notdir $(wildcard $(dir)/*.t3s)))
BINFILES	:=	$(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))

#---------------------------------------------------------------------------------
# use CXX for linking C++ projects, CC for standard C
#---------------------------------------------------------------------------------
ifeq ($(strip $(CPPFILES)),)
#---------------------------------------------------------------------------------
	export LD	:=	$(CC)
#---------------------------------------------------------------------------------
else
#---------------------------------------------------------------------------------
	export LD	:=	$(CXX)
#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------

#---------------------------------------------------------------------------------
ifeq ($(GFXBUILD),$(BUILD))
#---------------------------------------------------------------------------------
export T3XFILES :=  $(GFXFILES:.t3s=.t3x)
#---------------------------------------------------------------------------------
else
#---------------------------------------------------------------------------------
export ROMFS_T3XFILES	:=	$(patsubst %.t3s, $(GFXBUILD)/%.t3x, $(GFXFILES))
export T3XHFILES		:=	$(patsubst %.t3s, $(BUILD)/%.h, $(GFXFILES))
#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------

export OFILES_SOURCES 	:=	$(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)

export OFILES_BIN	:=	$(addsuffix .o,$(BINFILES)) \
			$(PICAFILES:.v.pica=.shbin.o) $(SHLISTFILES:.shlist=.shbin.o) \
			$(addsuffix .o,$(T3XFILES))

export OFILES := $(OFILES_BIN) $(OFILES_SOURCES)

export HFILES	:=	$(PICAFILES:.v.pica=_shbin.h) $(SHLISTFILES:.shlist=_shbin.h) \
			$(addsuffix .h,$(subst .,_,$(BINFILES))) \
			$(GFXFILES:.t3s=.h)

export INCLUDE	:=	$(foreach dir,$(INCLUDES),-I../$(dir)) \
			$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
			-I.

export LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib)

export _3DSXDEPS	:=	$(if $(NO_SMDH),,$(OUTPUT).smdh)

ifeq ($(strip $(ICON)),)
	icons := $(wildcard *.png)
	ifneq (,$(findstring $(TARGET).png,$(icons)))
		export APP_ICON := $(TOPDIR)/$(TARGET).png
	else
		ifneq (,$(findstring icon.png,$(icons)))
			export APP_ICON := $(TOPDIR)/icon.png
		endif
	endif
else
	export APP_ICON := ../$(ICON)
endif

ifeq ($(strip $(NO_SMDH)),)
	export _3DSXFLAGS += --smdh=../$(TARGET).smdh
endif

ifneq ($(ROMFS),)
	export _3DSXFLAGS += --romfs=../$(ROMFS)
endif

.PHONY: all clean cia

#---------------------------------------------------------------------------------
all: $(BUILD) $(GFXBUILD) $(DEPSDIR) $(ROMFS_T3XFILES) $(T3XHFILES)
	@$(MAKE) --no-print-directory -C $(BUILD) -f ../Makefile

$(BUILD):
	@mkdir -p $@

ifneq ($(GFXBUILD),$(BUILD))
$(GFXBUILD):
	@mkdir -p $@
endif

ifneq ($(DEPSDIR),$(BUILD))
$(DEPSDIR):
	@mkdir -p $@
endif

#---------------------------------------------------------------------------------
clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).3dsx $(TARGET).smdh $(TARGET).elf $(GFXBUILD) $(TARGET).cia
	@rm -fr build-release $(TARGET)-release.3dsx $(TARGET)-release.smdh $(TARGET)-release.elf

#---------------------------------------------------------------------------------
# make cia: installable CIA with the banner + jingle (needs bannertool and
# makerom on your PATH, and $(TARGET).rsf; see assets/README.md). Plain
# "make" still builds the .3dsx and never needs these.
# The CIA is the release: it is compiled separately in build-release with
# DEBUG_CHEATS=0 (into $(TARGET)-release.elf), so the debug .3dsx from plain
# "make" is left alone and the .cia never has the cheat menu.
#---------------------------------------------------------------------------------
RELEASE_TARGET := $(TARGET)-release
cia:
	@test $(APP_VER_MICRO) -le 15 -a $(APP_VER_MINOR) -le 63 || { echo "make cia: a 3DS version stops at Vx.63.15, bump the number before it instead"; exit 1; }
	@test -f $(RSF) || { echo "make cia: $(RSF) is missing (see assets/README.md, step 2b)"; exit 1; }
	@$(MAKE) --no-print-directory BUILD=build-release TARGET=$(RELEASE_TARGET) DEBUG_CHEATS=0 all
	@bannertool makebanner -i $(BANNER_IMAGE) -a $(BANNER_AUDIO) -o build-release/banner.bnr
	@bannertool makesmdh -s "$(APP_TITLE)" -l "$(APP_TITLE)" -p "$(APP_AUTHOR)" -i $(ICON) -o build-release/icon.icn
	@makerom -f cia -o $(TARGET).cia -target t -exefslogo -elf $(RELEASE_TARGET).elf -rsf $(RSF) -icon build-release/icon.icn -banner build-release/banner.bnr -ver $(TITLE_VER)
	@python3 assets/tools/cia_version.py $(TARGET).cia $(TITLE_VER)
	@echo built ... $(TARGET).cia

#---------------------------------------------------------------------------------
$(GFXBUILD)/%.t3x	$(BUILD)/%.h	:	%.t3s
#---------------------------------------------------------------------------------
	@echo $(notdir $<)
	@tex3ds -i $< -H $(BUILD)/$*.h -d $(DEPSDIR)/$*.d -o $(GFXBUILD)/$*.t3x

#---------------------------------------------------------------------------------
else

#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------
$(OUTPUT).3dsx	:	$(OUTPUT).elf $(_3DSXDEPS)

$(OFILES_SOURCES) : $(HFILES)

$(OUTPUT).elf	:	$(OFILES)

# A version bump in this Makefile rebuilds the title text and the app description
main.o update.o $(OUTPUT).smdh : $(TOPDIR)/Makefile

#---------------------------------------------------------------------------------
# you need a rule like this for each extension you use as binary data
#---------------------------------------------------------------------------------
%.bin.o	%_bin.h :	%.bin
#---------------------------------------------------------------------------------
	@echo $(notdir $<)
	@$(bin2o)

#---------------------------------------------------------------------------------
.PRECIOUS	:	%.t3x %.shbin
#---------------------------------------------------------------------------------
%.t3x.o	%_t3x.h :	%.t3x
#---------------------------------------------------------------------------------
	$(SILENTMSG) $(notdir $<)
	$(bin2o)

#---------------------------------------------------------------------------------
%.shbin.o %_shbin.h : %.shbin
#---------------------------------------------------------------------------------
	$(SILENTMSG) $(notdir $<)
	$(bin2o)

-include $(DEPSDIR)/*.d

#---------------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------------
