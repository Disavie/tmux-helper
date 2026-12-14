#include <linux/limits.h>
#include <ncurses.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
#include <string.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <limits.h>

#define DELIMITER "^" //going to use this as a delimiter to tokenize the response, if this causes you problems idk maybe dont put ^ in your tmux session names. weirdo
#define PIPE_READ 0
#define PIPE_WRITE 1
#define MAX_SESSIONS 64
#define CTRL_C 0x3
#define CTRL_D 0x4
#define CTRL_F 0x06
#define CTRL_N 0x0E
#define CTRL_P 0x10
#define KEY_ESCAPE 27


#define SEL_ON(w) wattron(w, COLOR_PAIR(COLOR_GREEN));
#define SEL_OFF(w) wattroff(w, COLOR_PAIR(COLOR_GREEN));


typedef enum{
  __NAME = 0, //<Dont use this, its for the formatted active-indicated name
  NAME,
  ACTIVE_COUNT,
  PATH,
  TCREAT,
  TACTIVE,
  ID
}reported_info_idx;
static const char *info_names[] = {
  NULL,
  "session name:    ",
  "active windows:  ",
  "session path:    ",
  "created on:      ",
  "last active:     ",
  "id:              "
};
#define INFO_FIELDS (sizeof(info_names)/sizeof(info_names[0]))

typedef enum{
  SESSION_PATH,
  SESSION_NAME,
  CREATE_BUTTON,

  SECT1_BREAK,
  ATTACH_ON_CREATE_BUTTON,
  CREATE_GIT_BUTTON,
  CREATE_PARENT_DIRS_BUTTON,
  AUTOSAVE_BUTTON,
  INCLUDE_BUILD_SCRIPTS_BUTTON,

}creation_info_idx;
static char new_name[NAME_MAX] = {0};
static char new_path[PATH_MAX] = {0};
static char *create_fields[][2] = {
  //Printed                                 //Default Value
  {"session path:    ",                      new_path},
  {"session name:    ",                      new_name},
  {"[CREATE]",                               " "},
  {"",                                       NULL},
  {"[ ] attach on creation?",                 "x"},
  {"[ ] start a git repo? (doesn't clobber)", "x"},
  {"[ ] create parent directories if needed?","x"},
  {"[ ] autosave session on detach? (TODO)",  " "},
  {"[ ] include build scripts? (TODO)",       " "},
};
#define CREATE_FIELDS ((int)(sizeof(create_fields)/sizeof(create_fields[0])))

static char *tmux_sessions[MAX_SESSIONS][INFO_FIELDS] = {0};
static int sess_count = 0;
static char buf[1024]; //general purpose buffer
static const int bufsz = 1024;
static int starty, startx;
static int tmux_env;
static int wcursx, wcursy;
static const char *pwd;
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
static void new_tmux_session(void *ignored);
static inline int min(const int a, const int b){return a < b ? a : b;};
static inline int is_active(WINDOW *w){ return w == WindowHandles[active_win].win;}
static inline int is_selected(int field_idx){return strcmp(create_fields[field_idx][1], "x") == 0;}
static void dim_if_inactive(WINDOW * win, WINDOW *applicant);
static void get_tmux_sessions2();
static void free_sessions_info();
static WINDOW * create_window(int y, int x, int my, int mx);
static int update_sessions_win(WINDOW *win, int sel_idx);
static int update_create_win(WINDOW *win, int sel_idx);
static int update_inf_win(WINDOW *win, int sel_idx);
static int update_creation_values(void *val, int sel_idx);
static int change_session_field(char *dest, int sel_idx, int fieldno);
static void fork_exec(const char **cmd);
static void tmux_fork_exec(const char **cmd);
static int get_path_from_fzf(char *out, size_t outsz);
static void set_name_from_path(const char *p);
void cleanup();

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
  use_default_colors();
  init_pair(COLOR_GREEN, COLOR_GREEN, -1);
  curs_set(0);
  mousemask(ALL_MOUSE_EVENTS & ~REPORT_MOUSE_POSITION,NULL);

  get_tmux_sessions2();
  getbegyx(stdscr, starty, startx);

  printw("q to exit");
  move(0,0);
  static int c;
  refresh();
  MEVENT ev;
  char selection[NAME_MAX];
  WindowHandles[SESSIONS_WIN].win =  create_window(starty, startx, LINES/2, COLS/2); 
  WindowHandles[SESSIONS_WIN].updater =  update_sessions_win;
  WindowHandles[INFO_WIN].win =  create_window(LINES/2, startx, LINES - getmaxy(WindowHandles[SESSIONS_WIN].win), COLS/2); 
  WindowHandles[INFO_WIN].updater =  update_inf_win;
  WindowHandles[CREATION_WIN].win = create_window(starty, startx + COLS/2, LINES, COLS/2);
  WindowHandles[CREATION_WIN].updater = update_create_win;
  pwd = getenv("PWD");
  set_name_from_path(pwd);
  strncpy(create_fields[SESSION_PATH][1], pwd, PATH_MAX);

  active_win = 0;
  int delta_idx = 0;

  for(;;){
    for(int i = 0; i < NO_WINS; i++){
      if(i == active_win)
        WindowHandles[i].updater(WindowHandles[i].win,delta_idx);
      else
        WindowHandles[i].updater(WindowHandles[i].win, 0);
    }

    if(is_active(WindowHandles[CREATION_WIN].win)){
      WindowHandle wh = WindowHandles[CREATION_WIN];
      if(wh.updater(wh.win,0) <  CREATE_BUTTON){
        curs_set(1);
        wmove(wh.win, wcursy, wcursx);
        wrefresh(wh.win);
      }
    }

    c = getch();
    curs_set(0);
    delta_idx = 0;
    switch (c){
      case CTRL_C:
        go = NULL;
        goto exit_loop;
      case CTRL_D:
        go = detach_session;
        goto exit_loop;
      case CTRL_F:
        if(is_active(WindowHandles[CREATION_WIN].win)){
          int sel_idx =WindowHandles[active_win].updater(WindowHandles[active_win].win, 0);
          if(sel_idx == SESSION_PATH){
            char p[PATH_MAX] = {0};
            int rc = get_path_from_fzf(p, sizeof(p));
            if(strlen(p) != 0){
              set_name_from_path(p);
              memset(create_fields[SESSION_PATH][1], 0, PATH_MAX * sizeof(char));
              strcpy(create_fields[SESSION_PATH][1], p);
            }
          }
        }
        break;
      case KEY_F(1):
        active_win = SESSIONS_WIN;
        break;
      case KEY_F(2):
        active_win = CREATION_WIN;
        break;
/* regular cases */
      case 'r':
        if(is_active(WindowHandles[SESSIONS_WIN].win)){
          int sel_idx =WindowHandles[active_win].updater(WindowHandles[active_win].win, 0);
          char *oldname_ptr = tmux_sessions[sel_idx][NAME]; //For freeing
          char oldname_cpy[NAME_MAX] = {0};
          strcpy(oldname_cpy, tmux_sessions[sel_idx][NAME]);//For use in the cmd

          char buffer[NAME_MAX] = {0};
          strcpy(buffer, tmux_sessions[sel_idx][NAME]);
          tmux_sessions[sel_idx][NAME] = buffer;
          if(change_session_field(buffer, sel_idx, NAME) != -1 ){
            const char *cmd[] = {"tmux", "rename-session", "-t", oldname_cpy, buffer, NULL};
            tmux_sessions[sel_idx][NAME] = strdup(buffer);
            free(oldname_ptr);
            fork_exec(cmd);
            get_tmux_sessions2();
          }
        }
        break;
      case 'e':

        if(is_active(WindowHandles[SESSIONS_WIN].win)){
          int sel_idx =WindowHandles[active_win].updater(WindowHandles[active_win].win, 0);
          char *oldpath_ptr = tmux_sessions[sel_idx][PATH]; //For freeing
          char oldpath_cpy[PATH_MAX] = {0};
          strcpy(oldpath_cpy, tmux_sessions[sel_idx][PATH]);//For use in the cmd

          char buffer[PATH_MAX] = {0};
          strcpy(buffer, tmux_sessions[sel_idx][PATH]);
          tmux_sessions[sel_idx][PATH] = buffer;
          if(change_session_field(buffer, sel_idx, PATH) != -1 ){
            const char *cmd[] = {"tmux", "-C", 
              "attach-session", "-t", tmux_sessions[sel_idx][NAME],
              "-c", buffer,
              NULL
            };
            tmux_sessions[sel_idx][PATH] = strdup(buffer);
            free(oldpath_ptr);
            tmux_fork_exec(cmd);
            get_tmux_sessions2();
          }
        }
        break;
      case 'd':
        if(is_active(WindowHandles[SESSIONS_WIN].win)){
          int sel_idx = WindowHandles[active_win].updater(WindowHandles[active_win].win, 0); 
          strncpy(selection, tmux_sessions[sel_idx][NAME], NAME_MAX);
          const char *cmd[] = {"tmux", "kill-session", "-t", selection, 0};
          fork_exec(cmd);
          get_tmux_sessions2();
        }
        break;


      case 'q':
        if(is_active(WindowHandles[SESSIONS_WIN].win) || WindowHandles[CREATION_WIN].updater(WindowHandles[CREATION_WIN].win,0) > SESSION_PATH){
          go = NULL;
          goto exit_loop;
        }
        else
          break;
      case '\t':
        active_win = (active_win + 1) % NO_WINS;
        break;
      case 'j':
        if(WindowHandles[active_win].win != WindowHandles[SESSIONS_WIN].win && WindowHandles[CREATION_WIN].updater(WindowHandles[CREATION_WIN].win,0) <= SESSION_PATH)
          break;
      case CTRL_N:
          delta_idx++;
        break;
      case 'k':
        if(WindowHandles[active_win].win != WindowHandles[SESSIONS_WIN].win && WindowHandles[CREATION_WIN].updater(WindowHandles[CREATION_WIN].win,0) <= SESSION_PATH)
          break;
      case CTRL_P:
          delta_idx--;
          break;
/* mouse */
      case KEY_MOUSE:
        if(getmouse(&ev) == OK){
          if(ev.bstate == BUTTON1_PRESSED || ev.bstate == BUTTON1_CLICKED){
            int y = ev.y;
            int x = ev.x;
            int target = y - 1; //top border

            if(wmouse_trafo(WindowHandles[SESSIONS_WIN].win, &ev.y , &ev.x, false)){
                active_win = SESSIONS_WIN;
                delta_idx = target - WindowHandles[active_win].updater(WindowHandles[active_win].win,0);
            }else if(wmouse_trafo(WindowHandles[CREATION_WIN].win, &y, &x, false)){
                active_win =CREATION_WIN;
            }
          }   
        break;
        }

      case '\r':
      case '\n':
      case KEY_ENTER:
        {
          int sel_idx = WindowHandles[active_win].updater(WindowHandles[active_win].win, 0); 
          if(WindowHandles[active_win].win == WindowHandles[SESSIONS_WIN].win){
            strncpy(selection, tmux_sessions[sel_idx][NAME], NAME_MAX);
            goto exit_loop;
          }else if(is_active(WindowHandles[CREATION_WIN].win)){
            if(sel_idx == CREATE_BUTTON){
              new_tmux_session(NULL);
              if(is_selected(ATTACH_ON_CREATE_BUTTON)){
                strncpy(selection, create_fields[SESSION_NAME][NAME], NAME_MAX);
                goto exit_loop;
              }else{
                get_tmux_sessions2();
              }
            }else{
              delta_idx++;
            }
          }
        }
      default:
        break;
    }
    if(is_active(WindowHandles[CREATION_WIN].win))
      update_creation_values(&c, WindowHandles[CREATION_WIN].updater(WindowHandles[CREATION_WIN].win, 0));
  }
exit_loop:
  cleanup();
  //Here we go!
  if(go != NULL)
    go((char *)selection);
  return EXIT_SUCCESS;
}

void
set_name_from_path(const char *p){
  char tempp[PATH_MAX] = {0};
  strcpy(tempp, p);

  if(p[strlen(p)-1] == '/'){
    tempp[strlen(p)-1] = 0;
  }
  memset(create_fields[SESSION_NAME][1], 0, NAME_MAX * sizeof(char));
  strcpy(create_fields[SESSION_NAME][1], strrchr(tempp, '/') + 1);

}
int
get_path_from_fzf(char *out, size_t outsz){
  def_prog_mode();        
  endwin();              

  FILE *fp = popen("fzf --walker=dir,hidden --walker-root=\"$HOME\"", "r");
  char line[4096];
  int got = 0, status = -1;
  if(fp){
    got = fgets(line, sizeof line, fp) != NULL;
    status = pclose(fp);
  }

  reset_prog_mode();        
  clearok(curscr, TRUE);   
  refresh();

  if(!got || status != 0)  
    return -1;

  line[strcspn(line, "\n")] = '\0';
  if(strlen(line) >= outsz)
    return -1;
  strcpy(out, line);
  return 0;
}

void
cleanup(){
  for(int i = 0; i < __NO_WINS; i++){
    delwin(WindowHandles[i].win);
  }
  free_sessions_info();
  endwin();

}
int
change_session_field(char *dest,int sel_idx, int fieldno){
  int c;
  for(;;){
    WINDOW *w = WindowHandles[INFO_WIN].win;
    int y = 1 + (fieldno - 1); //1-1 but if we add some other entries before fieldno then itll work lol
    int x = 1 + strlen(tmux_sessions[sel_idx][fieldno]) + strlen(info_names[fieldno]);
    wmove(w,y,x);
    wrefresh(w);

    curs_set(1);
    c = getch();
    curs_set(0);
    switch(c){
      case CTRL_C:
      case KEY_ESCAPE:
        return 1;
      case  KEY_BACKSPACE:
        tmux_sessions[sel_idx][fieldno][strlen(tmux_sessions[sel_idx][fieldno]) - 1] = '\0';
        break;
      case '\n':
        return 0;
      default:
        if(c < 127 && c > 31 && c != DELIMITER[0]) //In range of "% thru ~", excluding DELIMITER which for now is ^
          tmux_sessions[sel_idx][fieldno][strlen(tmux_sessions[sel_idx][fieldno])] = (char )c;

    }
    WindowHandles[INFO_WIN].updater(WindowHandles[INFO_WIN].win,sel_idx);
  }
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
  const char *cmd[] = {"tmux", "switch-client", "-t", sel, NULL};
  execvp(cmd[0], (char **)cmd);
}

void
attach_to_session(void *sel){
  if(sel == NULL)
    return;
  const char *cmd[] = {"tmux", "attach", "-t", sel, NULL};
  execvp(cmd[0], (char **)cmd);
}
/*
 * Thank you Carl Norum in 2010 for writing this for me
 */
static void _mkdirat(const char *dir) {
  char tmp[256];
  char *p = NULL;
  size_t len;

  snprintf(tmp, sizeof(tmp),"%s",dir);
  len = strlen(tmp);
  if (tmp[len - 1] == '/')
    tmp[len - 1] = 0;
  for (p = tmp + 1; *p; p++)
    if (*p == '/') {
      *p = 0;
      mkdirat(AT_FDCWD, tmp, S_IRWXU);
      *p = '/';
    }
}
void
new_tmux_session(void * ignored){
  //This funcion handles buttons being chcked except for the attach-on-create
  int st;
  char *path = create_fields[SESSION_PATH][1];
  if(is_selected(CREATE_PARENT_DIRS_BUTTON)){
    //Iterate and make all parents
    _mkdirat(path);
  }
  st = mkdirat(AT_FDCWD, path, S_IRWXU | S_IXGRP | S_IXOTH);
  //May fail, I don't really care

  if(is_selected(CREATE_GIT_BUTTON)){
    const char *cmd[] = {"git", "-C", path, "init", "-q", NULL};
    fork_exec(cmd);
  }
  /*Create from within nested:
   * 1. new-session -s <name> -c <path> [-d]
   */
#define  MAX_ARGS  16 // <Surely I won't need more than 16 args for one command bro
  const char *cmd[MAX_ARGS] = {\
    "tmux", "new-session",\
      "-s", create_fields[SESSION_NAME][1],\
      "-c", create_fields[SESSION_PATH][1],\
      "-d",\
      NULL,\
  };
  pid_t pid = fork();
  if(pid == 0){
    execvp(cmd[0], (char **)cmd);
    perror("shit.");
    exit(EXIT_FAILURE);
  }
  wait(&st);
#undef MAX_ARGS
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
  int ac = is_active(win);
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
    if(sel[i] == 0) continue;
    if(i == TACTIVE || i  == TCREAT){
      time_t t = (time_t)strtol(sel[i], NULL, 10);
      struct tm tm;
      char out[64];
      localtime_r(&t, &tm);
      strftime(out, sizeof out, "%a, %I:%M:%S %p (%D)", &tm);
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
  int ac = is_active(win);
  werase(win);
  static int cur_sel = 0;
  cur_sel += sel_idx;
  if(cur_sel > sess_count - 1) cur_sel = 0;
  if(cur_sel < 0) cur_sel = sess_count -1;
  WindowHandles[INFO_WIN].updater(WindowHandles[INFO_WIN].win, cur_sel);

  int my, mx;
  getmaxyx(win, my, mx);

  //Update info field
  if(ac) SEL_ON(win)
  box(win, 0, 0);
  SEL_OFF(win);

  wattron(win, A_BOLD);
  char *title="Active tmux Sessions";
  mvwprintw(win, 0, (mx - strlen(title))/2, "%s", title);

  wattron(win, A_DIM);
  char *keys = "[d]elete [r]ename [e]dit session dir";
  mvwprintw(win, my - 2, (mx - strlen(keys)) - 2 , "%s", keys);
  if(ac)wattroff(win, A_DIM);

  wattroff(win, A_BOLD);

  //Special case for no sessions active
  if(sess_count == 0){
    mvwprintw(win,1,1,"[No Active Sessions]");
  }


  int max_len = mx - 2 - 3; //-2 for borders, - 3 extra for the "n. "
  for(int i = 0; i < sess_count; i++){
    if(cur_sel == i) wattron(win, A_REVERSE);
    mvwprintw(win,i+1,1,"%d. %-*s", i+1, max_len, tmux_sessions[i][0]);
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
    case CREATE_PARENT_DIRS_BUTTON:
    case ATTACH_ON_CREATE_BUTTON:
      if(*(char *)val == ' '){
        create_fields[sel_idx][1] = strcmp(create_fields[sel_idx][1], " ") == 0  ? "x" : " " ;
      }
      break;
    case SESSION_NAME:
    case SESSION_PATH:
      {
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
            if(c < 127 && c > 31 && c != DELIMITER[0]) //In range of "% thru ~", excluding DELIMITER which for now is ^
              field[strlen(create_fields[sel_idx][1])] = *(char *)val;

        }
      }
      break;
    case CREATE_BUTTON:
      break;
  }
  return 0;
}

int
update_create_win(WINDOW *win, int sel_idx){
  dim_if_inactive(win, NULL);
  werase(win);
  static int cur_sel = 0;
  int ac = is_active(win);

  int prev_sel = cur_sel;
  cur_sel += sel_idx;

  //Logic for hanlding skipping the section break(s)
  switch(cur_sel){
    case SECT1_BREAK:
      if(prev_sel == SECT1_BREAK - 1)
        cur_sel++;
      else
        cur_sel--;
  }

  if(cur_sel > CREATE_FIELDS - 1) cur_sel = 0;
  if(cur_sel < 0) cur_sel = CREATE_FIELDS - 1;

  int my, mx;
  getmaxyx(win, my, mx);
  if(ac) SEL_ON(win)
    box(win, 0, 0);
  SEL_OFF(win);

  wattron(win, A_BOLD);
  char *title="New Session";
  mvwprintw(win, 0, (mx - strlen(title))/2, "%s", title);

  wattron(win, A_DIM);
  char *keys1 = "<C-f> for fzf";
  char *keys2= "+ <C-n> / - <C-p>";
  mvwprintw(win, my - 3, (mx - strlen(keys1)) - 2 , "%s", keys1);
  mvwprintw(win, my - 2, (mx - strlen(keys2)) - 2 , "%s", keys2);
  if(ac)wattroff(win, A_DIM);

  wattroff(win, A_BOLD);

  int max_len = getmaxx(win) - strlen(create_fields[SESSION_PATH][0]) - 2; // < added -2 to not overwrite borders
  for(int i = 0; i < CREATE_FIELDS; i++){
    if(cur_sel == i && ac) wattron(win, A_REVERSE);
    //Print the setting display first, in bold
    wattron(win, A_BOLD);
    switch(i){
      case SECT1_BREAK:
        {int temp = 1;
          while(temp < mx - 1){
            mvwaddch(win, i+1, temp, ACS_HLINE);
            temp++;
          }
        }
        break;
      case CREATE_BUTTON:
        mvwprintw(win,i+1, (mx - strlen(create_fields[i][0]))/2,"%s", create_fields[i][0]);
        break;
      default:
        mvwprintw(win,i+1,1,"%s", create_fields[i][0]);
    }
    wattroff(win, A_BOLD);
    //Now go back and print its current value
    switch(i){
      case AUTOSAVE_BUTTON:
      case CREATE_GIT_BUTTON:
      case INCLUDE_BUILD_SCRIPTS_BUTTON:
      case CREATE_PARENT_DIRS_BUTTON:
      case ATTACH_ON_CREATE_BUTTON:
          if(cur_sel == i){
            getyx(win, wcursy, wcursx);
            wcursx = 1 + strchr(create_fields[i][0], ' ') - create_fields[i][0];
          }
          mvwprintw(win, i+1, 1 + strchr(create_fields[i][0], ' ') - create_fields[i][0], "%s", create_fields[i][1]);
        break;
      case CREATE_BUTTON:
          if(cur_sel == i){
            getyx(win, wcursy, wcursx);
          }
        break;
      case SESSION_NAME:
      case SESSION_PATH:
        {
          const char *field = create_fields[i][1];
          mvwprintw(win, i+1, 1 + strlen(create_fields[i][0]), "%.*s", max_len, field);
          if(cur_sel == i){
            getyx(win, wcursy, wcursx);
          }
          break;
        }
    }
    if(cur_sel == i && ac) wattroff(win, A_REVERSE);
  }

  wrefresh(win);
  return cur_sel;
}

/*
 * Forks and execs the cmd, waits before returning
 */
void
fork_exec(const char **cmd){

  pid_t pid = fork();
  if(pid == 0){
    execvp(cmd[0], (char **)cmd);
    perror("shit.");
    exit(EXIT_FAILURE);
  }
  int st;
  wait(&st);
};

/*
 * Forks and execs the cmd, waits before returning
 * Special case for tmux-y commands where I need to unset TMUX
 */
void
tmux_fork_exec(const char **cmd){

  pid_t pid = fork();
  if(pid == 0){
    unsetenv("TMUX");
    int dev_null = open("/dev/null", O_RDWR);
    dup2(dev_null, STDIN_FILENO); //Send this to /dev/null
    dup2(dev_null, STDOUT_FILENO); //Send this to /dev/null
    execvp(cmd[0], (char **)cmd);
    perror("shit.");
    exit(EXIT_FAILURE);
  }
  int st;
  wait(&st);
};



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
                       "#{session_activity}"DELIMITER\
                       "#{session_id}";

    const char *cmd[] = {"tmux", "list-sessions", "-F", format, NULL};
    close(fd[PIPE_READ]);
    dup2(fd[PIPE_WRITE], STDOUT_FILENO);
    execvp(cmd[0], (char **)cmd);

  }
  close(fd[PIPE_WRITE]);
  memset(buf, 0, bufsz*sizeof(char));
  sess_count = 0;
  int bytes = read(fd[PIPE_READ], buf, sizeof(buf));
  buf[bufsz -1] = 0;
  close(fd[PIPE_READ]);
  char *lineb;
  char *tokb;
  char * line = strtok_r(buf, "\n", &lineb); //Current line
  waitpid(pid, NULL, 0);
  //free_sessions_info();
  for(int i = 0; i < MAX_SESSIONS; i++){
    if(line == NULL) break;

    char *tok = strtok_r(line, DELIMITER, &tokb);
    for(int j = 0; j < INFO_FIELDS; j++){
      tmux_sessions[sess_count][j] = strdup(tok);
      tok = strtok_r(NULL, DELIMITER, &tokb);
    }
    sess_count++;
    line = strtok_r(NULL, "\n", &lineb);
  }
  qsort(&tmux_sessions, sess_count, INFO_FIELDS * sizeof(char **), timecmp); //<Sort by recent activity
}
void
free_sessions_info(){
  for(int i = 0; i < sess_count; i++){
    for(int j = 0; j < INFO_FIELDS; j++){
      free(tmux_sessions[i][j]);
    }
  }
}
