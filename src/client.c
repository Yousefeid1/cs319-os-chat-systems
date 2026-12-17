/* CS319 Operating Systems project - System 1 (sockets + threads)
 * client.c : console client
 *
 * build : gcc client.c -o client -pthread
 * run   : ./client [server_ip]        (default 127.0.0.1)
 *
 * اكتب رسالة عادية -> تروح لكل اللي متصل
 * اكتب @اسم الرسالة  -> تروح للشخص ده لوحده
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <arpa/inet.h>
#include <sys/socket.h>

int sock;
char name[64];

void* recv_thread(void* arg){
  (void)arg;
  char buf[1024];
  while(1){
    memset(buf,0,sizeof(buf));
    int r = read(sock,buf,sizeof(buf)-1);
    if(r <= 0){ printf("disconnected from server\n"); fflush(stdout); break; }
    printf("%s",buf);
    fflush(stdout);
  }
  return NULL;
}

int main(int argc,char** argv){
  char ip[64];
  if(argc > 1) strcpy(ip,argv[1]);
  else strcpy(ip,"127.0.0.1");

  printf("name: ");
  fflush(stdout);
  if(fgets(name,64,stdin) == NULL) return 1;
  name[strcspn(name,"\n")] = 0;
  if(name[0] == '\0') strcpy(name,"guest");

  sock = socket(AF_INET,SOCK_STREAM,0);
  if(sock < 0){ perror("socket"); return 1; }
  struct sockaddr_in a;
  memset(&a,0,sizeof(a));
  a.sin_family = AF_INET;
  a.sin_port = htons(8080);
  inet_pton(AF_INET,ip,&a.sin_addr);
  if(connect(sock,(struct sockaddr*)&a,sizeof(a)) < 0){ perror("connect"); return 1; }
  printf("connected\n");

  /* أول حاجة بنعرّف السيرفر باسمنا، عشان يعرف يوجه الرسايل الخاصة */
  char hello[128];
  snprintf(hello,sizeof(hello),"NAME %s\n",name);
  write(sock,hello,strlen(hello));

  pthread_t t;
  pthread_create(&t,NULL,recv_thread,NULL);

  printf("type a message, or @name message for a private one\n");
  fflush(stdout);

  char line[1024];
  while(fgets(line,sizeof(line),stdin)){
    line[strcspn(line,"\n")] = 0;
    if(strlen(line) == 0) continue;
    char out[1200];
    snprintf(out,sizeof(out),"%s\n",line);
    write(sock,out,strlen(out));
  }
  close(sock);
  return 0;
}
