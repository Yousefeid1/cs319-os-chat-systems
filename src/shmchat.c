#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>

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

void lock(){
  struct sembuf op = {0,-1,0};
  semop(semid,&op,1);
}

void unlock(){
  struct sembuf op = {0,1,0};
  semop(semid,&op,1);
}

void* reader(void* arg){
  (void)arg;
  while(1){
    lock();
    while(last < sh->count){
      printf("%s", sh->msgs[last]);
      fflush(stdout);
      last++;
    }
    unlock();
    usleep(300000);
  }
  return NULL;
}

int main(){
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

  pthread_t t;
  pthread_create(&t,NULL,reader,NULL);

  char name[64];
  char buf[256];
  printf("name: ");
  fflush(stdout);
  if(fgets(name,64,stdin) == NULL) return 1;
  name[strcspn(name,"\n")] = 0;

  while(1){
    if(fgets(buf,256,stdin) == NULL) break;
    char line[400];
    snprintf(line,sizeof(line),"%s: %s",name,buf);
    lock();
    if(sh->count < MAXMSG){
      strcpy(sh->msgs[sh->count],line);
      sh->count++;
    }
    unlock();
  }
  return 0;
}
