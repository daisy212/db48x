#******************************************************************************
# fonts.mk                                                      DBxxxx boards
#******************************************************************************
#
#  ROM fonts of the DBxxxx boards, generated with tools/ttf2font.
#  Run from the top of the repository:
#
#    make -f dbxxxx/fonts.mk OUT=build/fonts      # in another folder
#    make -f dbxxxx/fonts.mk                      # fonts/*.cc (tracked)
#
#  The fx-CG50 build (dbxxxx/cg50) generates them in its build folder.
#  Needs g++ and the FreeType development files (pkg-config freetype2).
#  Font data can differ by a few bytes between FreeType versions.
#
#******************************************************************************

OUT      ?= fonts
TOOL     ?= tools/ttf2font/ttf2font
BASE_TTF  = fonts/FogSans-ddd.ttf
FIXED_TTF = fonts/IosevkaFixed-SemiBold-db48x.ttf

FONTS = EditorFont StackFont ReducedFont HelpFont \
        Fog24Font Fog32Font IosevkaFixed20Font IosevkaFixed23Font

# ttf2font options of each font
OPT_EditorFont         = -s 48 -S 80 -y -10
OPT_StackFont          = -s 32 -S 80 -y -8
OPT_ReducedFont        = -s 24 -S 80 -y -5
OPT_HelpFont           = -s 18 -S 80 -y -3
OPT_Fog24Font          = -s 21 -S 80 -y -4
OPT_Fog32Font          = -s 28 -S 80 -y -7
OPT_IosevkaFixed20Font = -s 16 -t 80 -y 2
OPT_IosevkaFixed23Font = -s 19 -t 80

TTF_EditorFont         = $(BASE_TTF)
TTF_StackFont          = $(BASE_TTF)
TTF_ReducedFont        = $(BASE_TTF)
TTF_HelpFont           = $(BASE_TTF)
TTF_Fog24Font          = $(BASE_TTF)
TTF_Fog32Font          = $(BASE_TTF)
TTF_IosevkaFixed20Font = $(FIXED_TTF)
TTF_IosevkaFixed23Font = $(FIXED_TTF)

all: $(FONTS:%=$(OUT)/%.cc)

$(TOOL): tools/ttf2font/ttf2font.cpp src/ids.tbl
	@mkdir -p $(@D)
	g++ -O2 -I src $< $$(pkg-config --cflags --libs freetype2) -o $@

.SECONDEXPANSION:
$(OUT)/%.cc: $$(TTF_$$*) $(TOOL) dbxxxx/fonts.mk
	@mkdir -p $(@D)
	$(TOOL) $(OPT_$*) $* $(TTF_$*) $@ > /dev/null

.PHONY: all
