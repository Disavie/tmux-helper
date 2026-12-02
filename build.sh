#!/usr/bin/bash
DEST="mgr"
CC="gcc"
SRC="./"
SRC_FILES="${SRC}main.c"
DBG_FLAGS="-g --fsanitize=address"
INC="-lncurses"
if [ "$1" == "--DEBUG" ]; then
  $CC $DBG_FLAGS $SRC_FILES $INC -o $DEST
else
  $CC $SRC_FILES $INC -o $DEST
fi

