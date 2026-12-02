#include <stdio.h>
#include <ncurses.h>
#include <stdlib.h>
#include <stdlib.h>
#include <unistd.h>
#include <panel.h>

WINDOW *primary;
#define MARGIN 0

static int maxy, maxx;
static int pstarty, pstartx;
static int pheight, pwidth;
static int rc;

typedef struct{
  int row;
  int col;
}Cursor;

static Cursor curs = {.row = 1, .col =1 };
static Cursor oldcurs = {.row = 1, .col =1 };

#define LOG(x) printf("LOG: %s",x);

int
creat_window(WINDOW **win, int sy, int sx, int h, int w){
  
  *win = newwin(h,w,sy,sx);
  box(*win, 0, 0);

  return 0;
}
int
movecursor(){
  //maxn is 1 greater than the width of primary, then subtract extra 1 for the border)
  if(curs.row < 1) curs.row = 1;
  else if(curs.row > maxy - 1 - 1) curs.row = maxy -1 - 1;
  if(curs.col < 1) curs.col = 1;
  else if(curs.col > maxx - 1 - 1) curs.col = maxx - 1 - 1;

  wmove(primary, curs.row, curs.col);
  return 0;
}
void
draw_rectangle(WINDOW *win, int y1, int x1, int y2, int x2) {
    mvwhline(win, y1, x1, 0, x2 - x1);
    mvwhline(win, y2, x1, 0, x2 - x1);

    mvwvline(win, y1, x1, 0, y2 - y1);
    mvwvline(win, y1, x2, 0, y2 - y1);

    mvwaddch(win, y1, x1, ACS_ULCORNER);
    mvwaddch(win, y2, x1, ACS_LLCORNER);
    mvwaddch(win, y1, x2, ACS_URCORNER);
    mvwaddch(win, y2, x2, ACS_LRCORNER);
}

int main(int argc, char *argv[]){
  initscr();
  cbreak(); //< using for now instead of raw(), i can let terminal handle ctrl sequences
  noecho();
  getmaxyx(stdscr, maxy, maxx);
  refresh();



  pstarty = 0;
  pstartx = 0;
  pheight = maxy;
  pwidth = maxx;

  rc = creat_window(&primary, pstarty, pstartx, pheight, pwidth);
  mvwprintw(primary, pstarty+1, pstartx+1, "Press q to quit");
  char c;
  for(;;){
    wclear(primary);
    draw_rectangle(primary, curs.row-1, 0+1, curs.row+1, maxx - 1- 1);
    box(primary, 0, 0); // < poop for now, wclear clears entire win so need to re-box it

    //TODO add a window stack and refresh in order, replace below with refresh_all()
    movecursor();

    //wrefresh does both of the below, calling them seperatly allows me to update many windows without multiple 'doupdates' essentially
    wnoutrefresh(primary);
    doupdate();
    c = getch();
    switch(c){
      case 'q':
        goto exit_loop;
      case 'h':
        curs.col--;
        break;
      case 'l':
        curs.col++;
        break;
      case 'j':
        curs.row++;
        break;
      case 'k':
        curs.row--;
        break;
    }
  }
exit_loop:
  endwin();

  return EXIT_SUCCESS;
}
