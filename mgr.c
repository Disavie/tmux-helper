#include <ncurses.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
#include <string.h>

#define PIPE_READ 0
#define PIPE_WRITE 1
#define MAX_SESSIONS 64
#define CTRL_C 0x3
#define CTRL_D 0x4


typedef enum{
  __NAME = 0, //<Dont use this, its for the formatted active-indicated name
  NAME,
  ACTIVE_COUNT,
  PATH,
  TCREAT,
  TACTIVE
}reported_info_idx;
static const char *info_names[] = {
  NULL,
  "session name:    ",
  "active windows:  ",
  "session path:    ",
  "created on:      ",
  "last active:     "
};
#define INFO_FIELDS (sizeof(info_names)/sizeof(info_names[0]))

typedef enum{
  SESSION_NAME,
  STARTING_PATH,

  AUTOSAVE_BUTTON,
  CREATE_GIT_BUTTON,
  INCLUDE_BUILD_SCRIPTS_BUTTON,

  CREATE_BUTTON,
}creation_info_idx;
#define MAXLEN_NAME 128
#define MAXLEN_PATH 128
static char new_name[MAXLEN_NAME] = {0};
static char new_path[MAXLEN_PATH] = {0};
static char *create_fields[][2] = {
  //Printed                                 //Current value
  {"session name:    ",                      new_name},
  {"session path:    ",                      new_path},
  {"[ ] autosave session on detach? (TODO)", " "},
  {"[ ] start a git repo?",                  " "},
  {"[ ] include build scripts? (TODO)",      " "},
  {"[LETS GO]",                              " "},
};
#define CREATE_FIELDS ((int)(sizeof(create_fields)/sizeof(create_fields[0])))

static char *tmux_sessions[MAX_SESSIONS][INFO_FIELDS];
static int sess_count = 0;
static char buf[1024]; //general purpose buffer
static const int bufsz = 1024;
static int starty, startx;
static int tmux_env;
static int sel_sess_idx = 0;
typedef struct{
  WINDOW *win;
  int (*updater)(WINDOW *, int);
}WindowHandle;

#define __NO_WINS 3
#define NO_WINS (__NO_WINS - 1)
#define SESSIONS_WIN 0
#define CREATION_WIN 1
#define INFO_WIN 2 
static WindowHandle WindowHandles[__NO_WINS]; //Use __NO_WINS to hide the INFO_WIN from the cycle
static int active_win;

static void detach_session(void *a);
static void attach_to_session(void *sel);
static void switch_to_session(void *sel);
static void new_tmux_session();
static inline int min(const int a, const int b){return a < b ? a : b;};
static inline int is_active(WINDOW *w){ return w == WindowHandles[active_win].win;}
static void dim_if_inactive(WINDOW * win, WINDOW *applicant);
static void get_tmux_sessions();
static void get_tmux_sessions2();
static WINDOW * create_window(int y, int x, int my, int mx);
static int update_sessions_win(WINDOW *win, int sel_idx);
static int update_create_win(WINDOW *win, int sel_idx);
static int update_inf_win(WINDOW *win, int sel_idx);
static int update_creation_values(void * val, int sel_idx);

static int
timecmp(const void *s1, const void *s2){
  const char *x = ((char **)(s1))[TACTIVE];
  const char *y = ((char **)(s2))[TACTIVE];
  int a = atoi(x);
  int b = atoi(y);
  return  (a < b) - (b < a);
};

void (*go)(void *);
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
  start_color();
  curs_set(0);
  mousemask(ALL_MOUSE_EVENTS & ~REPORT_MOUSE_POSITION,NULL);

  get_tmux_sessions2();
  qsort(&tmux_sessions, sess_count, INFO_FIELDS * sizeof(char **), timecmp); //<Sort by recent activity
  getbegyx(stdscr, starty, startx);

  printw("q to exit");
  move(0,0);
  static int c;
  refresh();
  MEVENT ev;
  const char *selection;
  WindowHandles[SESSIONS_WIN].win =  create_window(starty, startx, LINES/2, COLS/2); 
  WindowHandles[SESSIONS_WIN].updater =  update_sessions_win;
  WindowHandles[INFO_WIN].win =  create_window(LINES/2, startx, LINES - getmaxy(WindowHandles[SESSIONS_WIN].win), COLS/2); 
  WindowHandles[INFO_WIN].updater =  update_inf_win;
  WindowHandles[CREATION_WIN].win = create_window(starty, startx + COLS/2, LINES, COLS/2);
  WindowHandles[CREATION_WIN].updater = update_create_win;

  int tmy, tmx, sy, sx;
  getmaxyx(WindowHandles[SESSIONS_WIN].win, tmy, tmx);
  getbegyx(WindowHandles[SESSIONS_WIN].win, sy, sx);


  active_win = 0;
  int delta_idx = 0;

  for(;;){
    
    for(int i = 0; i < NO_WINS; i++){
      if(i == active_win)
        WindowHandles[i].updater(WindowHandles[i].win,delta_idx);
      else
        WindowHandles[i].updater(WindowHandles[i].win, 0);
    }

    c = getch();
    delta_idx = 0;
    switch (c){
      case CTRL_C:
        goto exit_loop;
      case CTRL_D:
        go = detach_session;
        break;
      case KEY_F(1):
        active_win = SESSIONS_WIN;
        break;
      case KEY_F(2):
        active_win = CREATION_WIN;
        break;
/* regular cases */
      case 'q':
        if(WindowHandles[active_win].win == WindowHandles[SESSIONS_WIN].win)
          goto exit_loop;
        break;
      case '\t':
        active_win = (active_win+1) % NO_WINS;
        break;
        break;
      case 'h':
        break;
      case 'l':
        break;
      case 'j':
        if(WindowHandles[active_win].win == WindowHandles[SESSIONS_WIN].win)
          delta_idx++;
        break;
      case 'k':
        if(WindowHandles[active_win].win == WindowHandles[SESSIONS_WIN].win)
          delta_idx--;
        break;
/* mouse */
      case KEY_MOUSE:
        if(getmouse(&ev) == OK){
          if(ev.bstate == BUTTON1_PRESSED || ev.bstate == BUTTON1_CLICKED){
            //TO DO Fix this!
            /*
            int y = ev.y;
            int x = ev.x;
            int target = y - 1; //top border

            if(wmouse_trafo(WindowHandles[SESSIONS_WIN].win, &ev.y , &ev.x, false)){
              WindowHandles[active_win].win = WindowHandles[SESSIONS_WIN].win;
              update_selection_window = update_sessions_win;

            }else if(wmouse_trafo(WindowHandles[CREATION_WIN].win, &y, &x, false)){
                WindowHandles[active_win].win = WindowHandles[CREATION_WIN].win;
                update_selection_window = update_create_win;

            }
            delta_idx = target - update_selection_window(WindowHandles[active_win].win,0);
            */
          }   
        break;
        }

      case '\r':
      case '\n':
      case KEY_ENTER:{
                       //Last entry is (null), set selection to NULL and we handle later
                       int sel_idx = WindowHandles[active_win].updater(WindowHandles[active_win].win, 0); // <0 doesnt update the selected idx
                       if(WindowHandles[active_win].win == WindowHandles[SESSIONS_WIN].win){
                         selection = tmux_sessions[sel_idx][NAME];
                         goto exit_loop;
                       }else{
                         delta_idx++;
                         //creation menu selection stuff
                       }
                     }
      default:
        break;
    }
    if(is_active(WindowHandles[CREATION_WIN].win))
      update_creation_values(&c, WindowHandles[CREATION_WIN].updater(WindowHandles[CREATION_WIN].win, 0));
  }
exit_loop:
  for(int i = 0; i < __NO_WINS; i++){
    delwin(WindowHandles[i].win);
  }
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
  const char *cmd[] = {"tmux", "switch-client", "-t", (char *)sel, NULL};
  execvp(cmd[0], (char **)cmd);
}

void
attach_to_session(void *sel){
  if(sel == NULL)
    return;
  const char *cmd[] = {"tmux", "attach", "-t", (char *)sel, NULL};
  execvp(cmd[0], (char **)cmd);
}

WINDOW*
create_window(int y, int x, int my, int mx){
  WINDOW *win = newwin(my,mx,y,x);
  box(win,0,0);
  wrefresh(win);
  return win;
}

void
dim_if_inactive(WINDOW * win, WINDOW *applicant) {
  if (applicant == NULL) applicant = win;
   if(win == WindowHandles[active_win].win)
     wattroff(applicant, A_DIM);
   else
     wattron(applicant, A_DIM); 
 }

int
update_inf_win(WINDOW *win, int sel_idx){
  dim_if_inactive(WindowHandles[SESSIONS_WIN].win,win);
  werase(win);
  box(win, 0, 0);
  wattron(win, A_BOLD);
  char *title="Session Info";
  mvwprintw(win, 0, (getmaxx(win) - strlen(title))/2, "%s", title);
  wattroff(win, A_BOLD);

  int max_len = getmaxx(win) - strlen(info_names[NAME]) - 2; // < added -2 to not overwrite borders

  char **sel = tmux_sessions[sel_idx];
  if(sel == NULL) return 1;
  for(int i = 1; i < INFO_FIELDS; i++){
    wattron(win, A_BOLD);
    mvwprintw(win,i,1,"%s", info_names[i]);
    wattroff(win, A_BOLD);
    if(i == TACTIVE || i  == TCREAT){
      time_t t = (time_t)strtol(sel[i], NULL, 10);
      struct tm tm;
      char out[64];
      localtime_r(&t, &tm);
      strftime(out, sizeof out, "%Y-%m-%d %H:%M:%S", &tm);
      wprintw(win,"%.*s",max_len, out);

    }else
      wprintw(win,"%.*s", max_len, sel[i]);

  }
  wrefresh(win);
  return 0;
}
int
update_sessions_win(WINDOW *win, int sel_idx){
  dim_if_inactive(win, NULL);
  static int cur_sel = 0;
  cur_sel += sel_idx;
  if(cur_sel > sess_count - 1) cur_sel = 0;
  if(cur_sel < 0) cur_sel = sess_count -1;
  WindowHandles[INFO_WIN].updater(WindowHandles[INFO_WIN].win, cur_sel);

  //Update info field
  box(win, 0, 0);
  wattron(win, A_BOLD);
  char *title="Active tmux Sessions";
  mvwprintw(win, 0, (getmaxx(win) - strlen(title))/2, "%s", title);
  wattroff(win, A_BOLD);


  for(int i = 0; i < sess_count; i++){
    if(cur_sel == i) wattron(win, A_REVERSE);
    mvwprintw(win,i+1,1,"%s", tmux_sessions[i][0]);
    if(cur_sel == i) wattroff(win, A_REVERSE);
  }
  wrefresh(win);
  return cur_sel;
}

int
update_creation_values(void * val, int sel_idx){
  switch(sel_idx){
    case AUTOSAVE_BUTTON:
    case CREATE_GIT_BUTTON:
    case INCLUDE_BUILD_SCRIPTS_BUTTON:
      if(*(char *)val == ' '){
        create_fields[sel_idx][1] = strcmp(create_fields[sel_idx][1], " ") == 0  ? "x" : " " ;
      }
      break;
    case SESSION_NAME:
    case STARTING_PATH:{
                         //TO DO make sure this doesnt go longer than MAXLEN_NAME or MAXLEN_PATH
                         //Extract below into own function
                         char *field = create_fields[sel_idx][1];
                         int c = *(int *)val;
                         switch(c){
                           case '\t':
                           case '\n':
                           case KEY_MOUSE:
                           //case KEY_F0: //<All function keys?
                             return 0;
                           case KEY_BACKSPACE:
                             field[strlen(create_fields[sel_idx][1]) - 1] = '\0';
                             break;
                            default:
                             field[strlen(create_fields[sel_idx][1])] = *(char *)val;

                         }
                       }
                       break;
    case CREATE_BUTTON:
                       new_tmux_session();
  }
  return 0;
}

void
new_tmux_session(){
  const char *path = create_fields[STARTING_PATH][1];
  if(strlen(path) == 0){
    path = "~";
  }
  const char *cmd[] = {"tmux", "new-session",\
      "-s", create_fields[SESSION_NAME][1],\
      "-c", path,\
      NULL};
  execvp(cmd[0], (char **)cmd);
}


int
update_create_win(WINDOW *win, int sel_idx){
  dim_if_inactive(win, NULL);
  werase(win);
  static int cur_sel = 0;
  static int first_update = 1; //< Used so the first update doesn't have anything in this window selected


  cur_sel += sel_idx;
  if(cur_sel > CREATE_FIELDS - 1) cur_sel = CREATE_FIELDS - 1;
  if(cur_sel < 0) cur_sel = 0;

  int my, mx;
  getmaxyx(win, my, mx);

  box(win, 0, 0);
  wattron(win, A_BOLD);
  char *title="New Session";
  mvwprintw(win, 0, (mx - strlen(title))/2, "%s", title);
  wattroff(win, A_BOLD);



  int section = 0;
  for(int i = 0; i < CREATE_FIELDS; i++){
    if(cur_sel == i && !first_update) wattron(win, A_REVERSE);
    //Print the setting display first
    if(i == CREATE_BUTTON)
      mvwprintw(win,my-2,mx/2,"%s", create_fields[i][0]);
    else
      mvwprintw(win,i+section+1,1,"%s", create_fields[i][0]);

    //Now go back and print its current value
    switch(i){
      case AUTOSAVE_BUTTON:
      case CREATE_GIT_BUTTON:
      case INCLUDE_BUILD_SCRIPTS_BUTTON:
          mvwprintw(win, i+section+1, 1 + strchr(create_fields[i][0], ' ') - create_fields[i][0], "%s", create_fields[i][1]);
        break;
      case CREATE_BUTTON:
        break;
      case SESSION_NAME:
      case STARTING_PATH:{
                           const char *field = create_fields[i][1];
                           mvwprintw(win, i+section+1, 1 + strlen(create_fields[i][0]), "%.*s", (int)strlen(field), field);
                           break;
                         }
    }

    if(cur_sel == i && !first_update) wattroff(win, A_REVERSE);

    if(i == STARTING_PATH) section++; //Spacer to seperate from user-entry and the 'buttons'
  }

  wrefresh(win);
  first_update = 0;
  return cur_sel;
}



#define DELIMITER "^" //going to use this as a delimiter to tokenize the response
void
get_tmux_sessions2(){

  int fd[2];
  pipe(fd);

  pid_t pid = fork();
  if(pid == 0){ //< child
   //First formatting of session_name  is for nice printing in the list, repeat at the end to place into the info 
  const char *format = "#{?session_attached,*,}#{session_name}"DELIMITER\
                        "#{session_name}"DELIMITER\
                       "#{session_windows}"DELIMITER\
                       "#{session_path}"DELIMITER\
                       "#{session_created}"DELIMITER\
                       "#{session_activity}";

    const char *cmd[] = {"tmux", "list-sessions", "-F", format, NULL};
    close(fd[PIPE_READ]);
    dup2(fd[PIPE_WRITE], STDOUT_FILENO);
    execvp(cmd[0], (char **)cmd);

  }
  close(fd[PIPE_WRITE]);
  int bytes = read(fd[PIPE_READ], buf, sizeof(buf));
  buf[bufsz -1] = 0;
  close(fd[PIPE_READ]);
  char *lineb;
  char *tokb;
  char * line = strtok_r(buf, "\n", &lineb); //Current line
  waitpid(pid, NULL, 0);

  for(int i = 0; i < MAX_SESSIONS; i++){
    char *tok = strtok_r(line, DELIMITER, &tokb);
    for(int j = 0; j < INFO_FIELDS; j++){
      tmux_sessions[sess_count][j] = tok;
      tok = strtok_r(NULL, DELIMITER, &tokb);
    }
    if(line == NULL) break;
    sess_count++;
    line = strtok_r(NULL, "\n", &lineb);
  }
}
