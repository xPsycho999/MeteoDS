# MeteoDS - BlocksDS build
# -------------------------
# Toolchain: Wonderful Toolchain / BlocksDS, whose dswifi has the WPA2-capable
# DSi-mode driver (devkitPro's classic dswifi is WEP/open only — that's why we
# switched). This Makefile just sets the project config and includes BlocksDS's
# default rom_arm9 rules.
#
# Build (from devkitPro's MSYS2 bash, pointing at the wonderful install):
#   export WONDERFUL_TOOLCHAIN=/c/msys64/opt/wonderful
#   export BLOCKSDS=$WONDERFUL_TOOLCHAIN/thirdparty/blocksds/core
#   make -C /h/Projekte/DSWetter
# (Or from the "Wonderful Toolchain Shell", where the /opt/wonderful defaults
# below are already correct.)

export WONDERFUL_TOOLCHAIN	?= /opt/wonderful
export BLOCKSDS			?= $(WONDERFUL_TOOLCHAIN)/thirdparty/blocksds/core
export BLOCKSDSEXT		?= $(WONDERFUL_TOOLCHAIN)/thirdparty/blocksds/external

# --- App identity (shown in the .nds banner / TWiLightMenu++) ---
NAME		:= MeteoDS
GAME_TITLE	:= MeteoDS
GAME_SUBTITLE	:= Weather for DS/DSi
GAME_AUTHOR	:= xPsycho999

# Unique cartridge game code, appended to ndstool. The stock "####"/HOMEBREW
# identity collides with every homebrew (breaks 3DS forwarders + per-game
# settings). NITROFSDIR is empty, so the default makefile leaves NDSTOOL_ARGS
# untouched and ours is used as-is.
NDSTOOL_ARGS	:= -g MTDS 01 "MeteoDS"

# --- Libraries: dswifi9 (WPA2) + libnds (incl. FAT/SD). -lm for lround(). ---
LIBS		:= -ldswifi9 -lnds9 -lm
LIBDIRS		:= $(BLOCKSDS)/libs/dswifi

# ARM7 core WITH dswifi support (no maxmod audio yet).
ARM7ELF		:= $(BLOCKSDS)/sys/arm7/main_core/arm7_dswifi.elf

include $(BLOCKSDS)/sys/default_makefiles/rom_arm9/Makefile
