#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <gtk/gtk.h>

#define SHMKEY 1234
#define SEMKEY 1235
#define MAXMSG 100

struct shared {
  int count;
  char msgs[MAXMSG][256];
};

struct shared *sh;
int semid;
int last = 0;
GtkWidget *view;
GtkWidget *entry;
char myname[64];

void lock(){
  struct sembuf op = {0,-1,0};
  semop(semid,&op,1);
}

void unlock(){
  struct sembuf op = {0,1,0};
  semop(semid,&op,1);
}

gboolean add_line(gpointer data){
  GtkTextBuffer *b = gtk_text_view_get_buffer(GTK_TEXT_VIEW(view));
  GtkTextIter end;
  gtk_text_buffer_get_end_iter(b,&end);
  gtk_text_buffer_insert(b,&end,data,-1);
  gtk_text_buffer_insert(b,&end,"\n",-1);
  g_free(data);
  return FALSE;
}

void* reader(void* arg){
  while(1){
    lock();
    while(last < sh->count){
      g_idle_add(add_line,g_strdup(sh->msgs[last]));
      last++;
    }
    unlock();
    usleep(300000);
  }
  return NULL;
}

void on_send(GtkWidget *w,gpointer data){
  const char *t = gtk_entry_get_text(GTK_ENTRY(entry));
  if(strlen(t)==0) return;
  char line[300];
  snprintf(line,300,"%s: %s",myname,t);
  lock();
  if(sh->count < MAXMSG){
    strcpy(sh->msgs[sh->count],line);
    sh->count++;
  }
  unlock();
  gtk_entry_set_text(GTK_ENTRY(entry),"");
  gtk_widget_grab_focus(entry);
}

int main(int argc,char **argv){
  int first = 0;
  int id = shmget(SHMKEY,sizeof(struct shared),IPC_CREAT|IPC_EXCL|0666);
  if(id >= 0) first = 1;
  else id = shmget(SHMKEY,sizeof(struct shared),0666);
  if(id < 0){ perror("shmget"); return 1; }
  sh = (struct shared*) shmat(id,NULL,0);

  semid = semget(SEMKEY,1,IPC_CREAT|0666);
  if(semid < 0){ perror("semget"); return 1; }

  if(first){
    sh->count = 0;
    semctl(semid,0,SETVAL,1);
    printf("shared memory created\n");
  }

  printf("name: ");
  fflush(stdout);
  if(fgets(myname,64,stdin) == NULL) return 1;
  myname[strcspn(myname,"\n")] = 0;

  gtk_init(&argc,&argv);

  GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(win),"Shm Chat");
  gtk_window_set_default_size(GTK_WINDOW(win),420,520);
  g_signal_connect(win,"destroy",G_CALLBACK(gtk_main_quit),NULL);

  GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL,6);
  gtk_container_set_border_width(GTK_CONTAINER(box),6);
  gtk_container_add(GTK_CONTAINER(win),box);

  view = gtk_text_view_new();
  gtk_text_view_set_editable(GTK_TEXT_VIEW(view),FALSE);
  gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(view),FALSE);
  GtkWidget *sw = gtk_scrolled_window_new(NULL,NULL);
  gtk_container_add(GTK_CONTAINER(sw),view);
  gtk_box_pack_start(GTK_BOX(box),sw,TRUE,TRUE,0);

  GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL,6);
  entry = gtk_entry_new();
  gtk_entry_set_placeholder_text(GTK_ENTRY(entry),"type a message");
  g_signal_connect(entry,"activate",G_CALLBACK(on_send),NULL);
  gtk_box_pack_start(GTK_BOX(hbox),entry,TRUE,TRUE,0);

  GtkWidget *btn = gtk_button_new_with_label("Send");
  g_signal_connect(btn,"clicked",G_CALLBACK(on_send),NULL);
  gtk_box_pack_start(GTK_BOX(hbox),btn,FALSE,FALSE,0);
  gtk_box_pack_start(GTK_BOX(box),hbox,FALSE,FALSE,0);

  gtk_widget_show_all(win);
  gtk_widget_grab_focus(entry);

  pthread_t t;
  pthread_create(&t,NULL,reader,NULL);

  gtk_main();
  return 0;
}
