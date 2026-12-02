#include <stdio.h>
#include <ncurses.h>
#include <stdlib.h>

int main(int argc, char *argv[]){
  initscr();
  cbreak(); //< using for now instead of raw(), i can let terminal handle ctrl sequences

  printw("Press q to quit\n");
  refresh();
  char c;
  for(;;){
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
