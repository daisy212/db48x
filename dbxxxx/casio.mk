#******************************************************************************
# casio.mk                                               DBxxxx fx-CG50 board
#******************************************************************************
#
#  All the files of the calculator in one folder, ready to copy to the root
#  of its drive, for those who do not build DB50X:
#
#    make db50x-casio                       # -> casio/ of this repository
#    make db50x-casio CASIO_OUT=/mnt/d/DB50X
#
#  Help of the 50-key keyboard and its index, font files (make dbf), add-in
#  (fxsdk build-cg in dbxxxx/cg50), config, library, keymap selected by
#  config/keymap50.cfg (no "File not found" at start), demo state selected by
#  state/state.cfg. Do not set CASIO_OUT to the calculator drive: its
#  state/ would be replaced.
#
#******************************************************************************

CASIO_OUT ?= casio
CASIO_G3A  = dbxxxx/cg50/DB50X.g3a

# make-it-quick sets .ONESHELL: the recipe is one script, stopped by set -e
db50x-casio:
	set -e
	$(MAKE) help/db50x.idx MODEL=dm32 NAME=db50x
	$(MAKE) dbf
	(cd dbxxxx/cg50 && fxsdk build-cg)
	mkdir -p $(CASIO_OUT)/help $(CASIO_OUT)/fonts $(CASIO_OUT)/data
	cp $(CASIO_G3A) $(CASIO_OUT)/
	rsync -a --delete config library state $(CASIO_OUT)/
	rsync -a --delete fonts/dbf/ $(CASIO_OUT)/fonts/
	rsync -a --delete help/img $(CASIO_OUT)/help/
	cp help/db50x.md help/db50x.idx $(CASIO_OUT)/help/
	printf 'config/db50x.50k' > $(CASIO_OUT)/config/keymap50.cfg
	printf '/state/Demo.48S' > $(CASIO_OUT)/state/state.cfg
	printf 'Your own files.\r\n' > $(CASIO_OUT)/data/README.txt

.PHONY: db50x-casio
