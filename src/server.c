/* CS319 Operating Systems project - System 1 (sockets + threads)
 * server.c : broadcast chat + private messages
 *
 * build : gcc server.c -o server -pthread
 * run   : ./server
 *
 * Protocol (one line = one message, ended by '\n'):
 *   client -> server first line : NAME <name>
 *   client -> server            : <text>            broadcast to everyone else
 *   client -> server            : @<name> <text>    private to that user only
 *   server -> client            : <name>: <text>    a broadcast
 *                                 [private] <name>: <text>
 *                                 [private to <name>] <text>
 *                                 [server] ...      join / leave / errors
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <stdlib.h>
#include <signal.h>
#include <strings.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#define PORT    8080
#define MAXC    10
#define NAMELEN 32

typedef struct {
  int  fd;
  char name[NAMELEN];
} client_t;

client_t cl[MAXC];
int n = 0;
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;

/* يبعت نص لعميل واحد */
static void send_to(int fd, const char *s){
  write(fd, s, strlen(s));
}

/* يبعت لكل العملاء ما عدا skip  (skip = -1 يعني للكل) */
static void send_all(int skip, const char *s){
  for(int i = 0; i < n; i++)
    if(cl[i].fd != skip) write(cl[i].fd, s, strlen(s));
}

/* يقرا سطر كامل من السوكيت.
 * TCP مش بيحافظ على حدود الرسائل، فبنجمع في بفر خاص بكل ثريد
 * (__thread) لحد ما نلاقي \n.  بيرجع 1 لو جاله سطر، 0 لو الاتصال اتقفل. */
static __thread char inbuf[4096];
static __thread int  inlen = 0;

static int read_line(int fd, char *out, int max){
  while(1){
    char *nl = memchr(inbuf, '\n', inlen);
    if(nl){
      int linelen = (int)(nl - inbuf);
      int copy = linelen < max-1 ? linelen : max-1;
      memcpy(out, inbuf, copy);
      out[copy] = '\0';
      int rest = inlen - linelen - 1;
      memmove(inbuf, nl+1, rest);
      inlen = rest;
      int l = (int)strlen(out);
      if(l > 0 && out[l-1] == '\r') out[l-1] = '\0';
      return 1;
    }
    if(inlen >= (int)sizeof(inbuf)-1) inlen = 0;
    int r = read(fd, inbuf+inlen, sizeof(inbuf)-1-inlen);
    if(r <= 0) return 0;
    inlen += r;
  }
}

static void* handle(void* arg){
  int  c = (int)(long)arg;
  char line[1024];
  char msg[1300];
  char name[NAMELEN];

  /* أول سطر من العميل: NAME <اسمه> */
  if(!read_line(c, line, sizeof(line))){ close(c); return NULL; }
  const char *src = (strncasecmp(line, "NAME ", 5) == 0) ? line + 5 : line;
  snprintf(name, sizeof(name), "%.31s", src);
  if(name[0] == '\0') snprintf(name, sizeof(name), "guest");

  pthread_mutex_lock(&m);
  if(n >= MAXC){
    pthread_mutex_unlock(&m);
    send_to(c, "[server] room is full\n");
    close(c);
    return NULL;
  }
  cl[n].fd = c;
  snprintf(cl[n].name, sizeof(cl[n].name), "%s", name);
  n++;
  snprintf(msg, sizeof(msg), "[server] %s joined (online %d)\n", name, n);
  send_all(c, msg);
  pthread_mutex_unlock(&m);
  printf("%s joined, online = %d\n", name, n);
  fflush(stdout);

  while(read_line(c, line, sizeof(line))){
    if(line[0] == '\0') continue;

    if(line[0] == '@'){
      /* @اسم الكلام   أو   @اسم: الكلام */
      char target[NAMELEN];
      int i = 1, t = 0;
      while(line[i] && line[i] != ' ' && line[i] != ':' && t < NAMELEN-1)
        target[t++] = line[i++];
      target[t] = '\0';
      while(line[i] == ' ' || line[i] == ':') i++;
      const char *body = line + i;

      pthread_mutex_lock(&m);
      int found = -1;
      for(int k = 0; k < n; k++)
        if(strcmp(cl[k].name, target) == 0){ found = k; break; }

      if(found >= 0){
        snprintf(msg, sizeof(msg), "[private] %s: %s\n", name, body);
        send_to(cl[found].fd, msg);
        snprintf(msg, sizeof(msg), "[private to %s] %s\n", target, body);
        send_to(c, msg);
      } else {
        snprintf(msg, sizeof(msg), "[server] no user named %s\n", target);
        send_to(c, msg);
      }
      pthread_mutex_unlock(&m);
    } else {
      pthread_mutex_lock(&m);
      snprintf(msg, sizeof(msg), "%s: %s\n", name, line);
      send_all(c, msg);
      pthread_mutex_unlock(&m);
    }
  }

  /* العميل قفل الاتصال */
  pthread_mutex_lock(&m);
  for(int k = 0; k < n; k++)
    if(cl[k].fd == c){
      for(int j = k; j < n-1; j++) cl[j] = cl[j+1];
      n--;
      break;
    }
  snprintf(msg, sizeof(msg), "[server] %s left (online %d)\n", name, n);
  send_all(-1, msg);
  pthread_mutex_unlock(&m);
  close(c);
  printf("%s left, online = %d\n", name, n);
  fflush(stdout);
  return NULL;
}

int main(){
  signal(SIGPIPE, SIG_IGN);   /* لو عميل مات وسط الكتابة، السيرفر ميقعش */

  int s = socket(AF_INET, SOCK_STREAM, 0);
  if(s < 0){ perror("socket"); return 1; }

  int opt = 1;
  setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

  struct sockaddr_in a;
  memset(&a, 0, sizeof(a));
  a.sin_family = AF_INET;
  a.sin_port = htons(PORT);
  a.sin_addr.s_addr = INADDR_ANY;

  if(bind(s, (struct sockaddr*)&a, sizeof(a)) < 0){ perror("bind"); return 1; }
  if(listen(s, 5) < 0){ perror("listen"); return 1; }
  printf("server listening on port %d\n", PORT);
  fflush(stdout);

  while(1){
    int c = accept(s, NULL, NULL);
    if(c < 0) continue;
    pthread_t t;
    pthread_create(&t, NULL, handle, (void*)(long)c);
    pthread_detach(t);
  }
  return 0;
}
