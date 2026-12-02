#!/usr/bin/bash
DEST="mgr"
CC="gcc"
SRC="./"
SRC_FILES="${SRC}main.c"
DBG_FLAGS="-g --fsanitize=address"
if [ "$1" == "--DEBUG" ]; then
  $CC $DBG_FLAGS $SRC_FILES -o $DEST
else
  $CC $SRC_FILES -o $DEST
fi

