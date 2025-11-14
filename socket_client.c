#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <pthread.h>

void* handle_server(void* arg) {
    int sockfd = *(int*)arg;
    free(arg);
    pthread_detach(pthread_self());
    char recv_buffer[1024];
    int n;

    while ((n = read(sockfd, recv_buffer, 1023)) > 0) { 
        recv_buffer[n] = '\0';
        
        printf("\r                                                          \r");
        printf("Server replied: %s\n", recv_buffer); 
        printf("Enter message: ");
        fflush(stdout);
    }

    printf("Server disconnected.\n");
    return NULL;
}

int main(int argc, char** argv )
{ 
  int    sockfd;
  struct sockaddr_in serv_addr;

  if (argc!=2) {printf ("usage: socket_client port\n");exit(0);}
 
  printf ("client starting\n");  

  bzero((char*) &serv_addr, sizeof(serv_addr));
  serv_addr.sin_family       = AF_INET;
  if (inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr)
		<= 0) {
		printf(
			"\nInvalid address/ Address not supported \n");
		return -1;
	}
  serv_addr.sin_port= htons(atoi(argv[1]));

  if ((sockfd=socket(AF_INET,SOCK_STREAM,0))<0)
    {printf("socket error\n");exit(0);}
  
  if (connect(sockfd,(struct sockaddr*)&serv_addr,sizeof(serv_addr))<0)
    {printf("socket error\n");exit(0);}
    
  printf("Connected to server.\n");

  pthread_t thread_id;
  int* sock_ptr = malloc(sizeof(int));
  *sock_ptr = sockfd;
  if (pthread_create(&thread_id, NULL, handle_server, (void*)sock_ptr) < 0) {
      perror("could not create receiver thread");
      close(sockfd);
      exit(1);
  }

  char buffer[1024];

  printf("Enter message: ");
  fflush(stdout); 

  while (fgets(buffer, 1023, stdin) != NULL) {
      write(sockfd, buffer, strlen(buffer)); //
  }
  
  printf("Input loop finished. Closing socket.\n");
  close(sockfd); 
  return 1;
}