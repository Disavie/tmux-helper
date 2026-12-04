#!/usr/bin/bash
reset
INSTALL_PATH="${HOME}/.local/bin/"
OF="mgr"
CC="gcc"
SRC="./"
SRC_FILES="${SRC}mgr.c"
FLAGS="-Wall"
DBG_FLAGS="${FLAGS} -g -fsanitize=address -O0"
INC="-lncurses"
if [ "$1" == "--DEBUG" ]; then
  $CC $DBG_FLAGS $SRC_FILES $INC -o $OF
else
  $CC $FLAGS $SRC_FILES $INC -o $OF
fi
cp "./${OF}" "${INSTALL_PATH}${OF}"
