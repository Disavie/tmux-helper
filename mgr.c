#include <ncurses.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <string.h>

#define PIPE_READ 0
#define PIPE_WRITE 1
#define MAX_SESSIONS 64
#define CTRL_C 0x3
#define CTRL_D 0x4

typedef struct{
  int row;
  int col;
}Cursor;


static const char *tmux_sessions[MAX_SESSIONS];
static int sess_count = 0;
static Cursor curs;
static char buf[512];
static int starty, startx;
static int tmux_env;
void (*go)(void *);
static int sel_sess_idx = 0;

void detach_session(void *a);
void attach_to_session(void *sel);
void switch_to_session(void *sel);
static inline int min(const int a, const int b){return a < b ? a : b;};
void get_tmux_sessions();
WINDOW * create_window(int y, int x, int my, int mx);
void print_selection_win(WINDOW *win);

int
main (int argc, char * argv[]){
  //Are we in tmux already?
  tmux_env = getenv("TMUX") != NULL ? 1 : 0; 
  if(tmux_env) go = switch_to_session;
  else go = attach_to_session;

  initscr();
  noecho(); // echo()
  //cbreak(); //or use raw()
  raw();
  keypad(stdscr, true); //<  Allow function keys
//  start_color();
  mousemask(ALL_MOUSE_EVENTS & ~REPORT_MOUSE_POSITION,NULL);

  get_tmux_sessions();
  getbegyx(stdscr, starty, startx);


  printw("q to exit");
  move(0,0);
  static int c;
  refresh();
  MEVENT ev;
  const char *selection;
  WINDOW *tmux_sessions_win = create_window(starty, startx, min(LINES,sess_count + 2), COLS); 

  int tmy, tmx, sy, sx;
  getmaxyx(tmux_sessions_win, tmy, tmx);
  getbegyx(tmux_sessions_win, sy, sx);

  int cy = sy + tmy;   // first row below the sessions window
  int cx = sx;         // align with its left edge
  WINDOW *creation_win = create_window(cy, cx, LINES-tmy, COLS); 

  WINDOW *active_win = tmux_sessions_win;
  for(;;){
    if(active_win == tmux_sessions_win)
      print_selection_win(active_win);
    else{
      ;
    }
    c = getch();
    switch (c){
      case CTRL_C:
        goto exit_loop;
      case CTRL_D:
        go = detach_session;
        break;
/* regular cases */
      case 'q':
        goto exit_loop;
      case 'h':
        break;
      case 'l':
        break;
      case 'j':
        sel_sess_idx++;
        break;
      case 'k':
        sel_sess_idx--;
        break;
      case KEY_MOUSE:
        if(getmouse(&ev) == OK){
          if(ev.bstate == BUTTON1_PRESSED | ev.bstate == BUTTON1_CLICKED){
            if(wmouse_trafo(active_win, &ev.y , &ev.x, true)){
              sel_sess_idx = ev.y - 1;
              //TODO FIX
            }
          }   
        break;
        }
      case '\r':
      case '\n':
      case KEY_ENTER:
        //Last entry is (null), set selection to NULL and we handle later
        selection = sel_sess_idx != sess_count-1 ? tmux_sessions[sel_sess_idx] : NULL;
        goto exit_loop;
      default:
        break;
    }
  }
exit_loop:
  delwin(creation_win);
  delwin(tmux_sessions_win);
  endwin();
  //Here we go!
  go((char *)selection);
  return EXIT_SUCCESS;
}

void
detach_session(void * a){
  const char *cmd[] = {"tmux", "detach", NULL};
  execvp(cmd[0], (char **)cmd);
}

void
switch_to_session(void *sel){
  if(sel == NULL)
    return;
  char *selected = (char *)sel;
  //Selection is a full description, only pass up until the first ':' and let tmux fuzzy figure it out from there
  selected[strchr(selected,':') - selected] = 0;
  const char *cmd[] = {"tmux", "switch-client", "-t", sel, NULL};
  execvp(cmd[0], (char **)cmd);
}

void
attach_to_session(void *sel){
  if(sel == NULL)
    return;
  //Selection is a full description, only pass up until the first ':' and let tmux fuzzy figure it out from there
  char *selected = (char *)sel;
  selected[strchr(selected,':') - selected] = 0;
  const char *cmd[] = {"tmux", "attach", "-t", sel, NULL};
  execvp(cmd[0], (char **)cmd);
}

void
get_tmux_sessions(){

  int fd[2];
  pipe(fd);

  pid_t pid = fork();
  if(pid == 0){ //< child
    const char *cmd[] = {"tmux", "list-sessions", NULL};
    close(fd[PIPE_READ]);
    dup2(fd[PIPE_WRITE], STDOUT_FILENO);
    execvp(cmd[0], (char **)cmd);

  }
  close(fd[PIPE_WRITE]);
  int bytes = read(fd[PIPE_READ], buf, sizeof(buf));
  buf[512 -1] = 0;
  close(fd[PIPE_READ]);
  char * s = strtok(buf, "\n");
  waitpid(pid, NULL, 0);

  for(int i = 0; i < MAX_SESSIONS; i++){
    tmux_sessions[sess_count++] = s;
    if(s == NULL) break;
    s = strtok(NULL, "\n");
  }
}

WINDOW*
create_window(int y, int x, int my, int mx){
  WINDOW *win = newwin(my,mx,y,x);
  box(win,0,0);
  wrefresh(win);
  return win;
}
void
print_selection_win(WINDOW *win){

    if(sel_sess_idx > sess_count - 1) sel_sess_idx = sess_count - 1;
    if(sel_sess_idx < 0) sel_sess_idx = 0;

    wattron(win, A_BOLD);
    char *title="Active tmux sessions:";
    mvwprintw(win, 0, (getmaxx(win) - strlen(title))/2, "%s", title);
    wattroff(win, A_BOLD);

    for(int i = 0; i < sess_count; i++){
      if(sel_sess_idx == i) wattron(win, A_REVERSE);
      mvwprintw(win,i+1,1,"%s", tmux_sessions[i]);
      if(sel_sess_idx == i) wattroff(win, A_REVERSE);
    }
    wrefresh(win);
}
