/* CS319 Operating Systems project - System 1 (sockets + threads)
 * gui_client.c : GTK3 client
 *
 * build : gcc gui_client.c -o gui_client -pthread `pkg-config --cflags --libs gtk+-3.0`
 * run   : ./gui_client [server_ip]
 *
 * رسالة عادية -> broadcast لكل اللي متصل
 * @اسم الرسالة -> private للشخص ده
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <stdlib.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <gtk/gtk.h>

#define PORT 8080

int sock;
char myname[64];
GtkWidget *view;
GtkWidget *entry;

gboolean add_line(gpointer data){
  GtkTextBuffer *b = gtk_text_view_get_buffer(GTK_TEXT_VIEW(view));
  GtkTextIter end;
  gtk_text_buffer_get_end_iter(b,&end);
  gtk_text_buffer_insert(b,&end,data,-1);
  g_free(data);
  return FALSE;
}

void* recv_thread(void* arg){
  char buf[1024];
  while(1){
    memset(buf,0,sizeof(buf));
    int r = read(sock,buf,sizeof(buf)-1);
    if(r <= 0){
      g_idle_add(add_line,g_strdup("disconnected from server\n"));
      break;
    }
    g_idle_add(add_line,g_strdup(buf));
  }
  return NULL;
}

void on_send(GtkWidget *w,gpointer data){
  const char *t = gtk_entry_get_text(GTK_ENTRY(entry));
  if(strlen(t) == 0) return;
  char out[1200];
  snprintf(out,sizeof(out),"%s\n",t);
  write(sock,out,strlen(out));
  gtk_entry_set_text(GTK_ENTRY(entry),"");
  gtk_widget_grab_focus(entry);
}

int main(int argc,char** argv){
  char ip[64];
  if(argc > 1) strcpy(ip,argv[1]);
  else strcpy(ip,"127.0.0.1");

  printf("name: ");
  fflush(stdout);
  if(fgets(myname,64,stdin) == NULL) return 1;
  myname[strcspn(myname,"\n")] = 0;
  if(myname[0] == '\0') strcpy(myname,"guest");

  sock = socket(AF_INET,SOCK_STREAM,0);
  if(sock < 0){ perror("socket"); return 1; }
  struct sockaddr_in a;
  memset(&a,0,sizeof(a));
  a.sin_family = AF_INET;
  a.sin_port = htons(PORT);
  inet_pton(AF_INET,ip,&a.sin_addr);
  if(connect(sock,(struct sockaddr*)&a,sizeof(a)) < 0){ perror("connect"); return 1; }
  printf("connected to %s\n",ip);
  fflush(stdout);

  /* تعريف الاسم للسيرفر قبل أي رسالة */
  char hello[128];
  snprintf(hello,sizeof(hello),"NAME %s\n",myname);
  write(sock,hello,strlen(hello));

  gtk_init(&argc,&argv);

  GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(win),"Chat");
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
  gtk_entry_set_placeholder_text(GTK_ENTRY(entry),"message, or @name message for private");
  g_signal_connect(entry,"activate",G_CALLBACK(on_send),NULL);
  gtk_box_pack_start(GTK_BOX(hbox),entry,TRUE,TRUE,0);

  GtkWidget *btn = gtk_button_new_with_label("Send");
  g_signal_connect(btn,"clicked",G_CALLBACK(on_send),NULL);
  gtk_box_pack_start(GTK_BOX(hbox),btn,FALSE,FALSE,0);
  gtk_box_pack_start(GTK_BOX(box),hbox,FALSE,FALSE,0);

  gtk_widget_show_all(win);
  gtk_widget_grab_focus(entry);

  pthread_t t;
  pthread_create(&t,NULL,recv_thread,NULL);

  gtk_main();
  close(sock);
  return 0;
}
