#include <stdio.h>
#include <ncurses.h>
#include <stdlib.h>
#include <stdlib.h>
#include <unistd.h>

WINDOW *primary;
#define MARGIN 0

static int maxy, maxx;
static int pstarty, pstartx;
static int pheight, pwidth;
static int rc;

int
creat_window(WINDOW **win, int sy, int sx, int h, int w){
  
  *win = newwin(h,w,sy,sx);
  box(*win, 0, 0);

  return 0;
}


int main(int argc, char *argv[]){
  initscr();
  cbreak(); //< using for now instead of raw(), i can let terminal handle ctrl sequences
  getmaxyx(stdscr, maxy, maxx);
  printf("%d / %d\n", maxy, maxx);
  pstarty = 0;
  pstartx = 0;
  pheight = maxy;
  pwidth = maxx;

  rc = creat_window(&primary, pstarty, pstartx, pheight, pwidth);

  wprintw(primary, "Press q to quit\n");

  char c;
  for(;;){
    refresh();
    wrefresh(primary);
    c = getch();

    switch(c){
      case 'q':
        goto exit_loop;
    }
  }
exit_loop:
  endwin();

  return EXIT_SUCCESS;
}
