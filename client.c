//
//  client.c
//  Lab2
//
//  Created by David Sovann on 13/8/2025.
//

/*
 TCP Client that connects to a server and sends user messages
 1 Connects to a server at specified hostname on port 5280
 2 Allows user to input messages terminated with '&'
 3 Supports exit command 'X'
 4 Displays server responses
 Usage: ./client localhost
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>

#define SERVER_PORT 5280 /* my student id*/
#define BUFFER_SIZE 512 /* Maximum message buffer size*/
#define TERMINATION_CHAR '&' /* Message termination character*/

/*
 1 Validate command line arguments
 2 Create TCP socket
 3 Resolve server hostname
 4 Establish connection
 5 Enter interactive message loop
 6 Cleanup and exit
 */
int main(int argc, char *argv[])
{
    int sockfd; /* Connection socket */
    struct sockaddr_in server; /* Server address info */
    struct hostent *server_details; /* REsolved server info */
    char buffer[BUFFER_SIZE]; /* for server responses */
    char message[BUFFER_SIZE]; /* For user input */
    
    /* Validate command line arguments */
    
    if (argc != 2)
    {
        fprintf(stderr, "Usage: %s server_hostname\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    /*
     Create TCP socket using IPv4 protocol
     - AF_INET = IPv4
     - SOCK_STREAM = TCP
     - 0 = defual protocol
     */
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0)
    {
        perror("Client: Error creating socket");
        exit(EXIT_FAILURE);
    }

    /* Resovle server hostname (like "localhost") to IP address */
    server_details = gethostbyname(argv[1]);
    if (server_details == NULL)
    {
        fprintf(stderr, "Client: Error - no such host\n");
        exit(EXIT_FAILURE);
    }

    /* Set up server address structure */
    memset(&server, 0, sizeof(server)); /* Clear the structure */
    server.sin_family = AF_INET;  /* IPv4 */
    
    /* Copy the resolved IP address into structure */
    memcpy(&server.sin_addr.s_addr, server_details->h_addr, server_details->h_length);
    /* Port in network byte order */
    server.sin_port = htons(SERVER_PORT);

    // Establish connection to server
    if (connect(sockfd, (struct sockaddr *)&server, sizeof(server)) < 0)
    {
        perror("Client: Error connecting");
        exit(EXIT_FAILURE);
    }
    
    printf("Client: Connected to server %s on port %d\n", argv[1], SERVER_PORT);

    /*  Main message loop run until user enter 'X' */
    while (1)
    {
        /* Prompt for message and read input */
        printf("Enter message (end with '%c' or 'X' to exit): ", TERMINATION_CHAR);
        fgets(message, BUFFER_SIZE, stdin);

        /*  Remove newline and prepare message */
        message[strcspn(message, "\n")] = '\0';
        
        /* Handle exit command */
        if (message[0] == 'X' && message[1] == '\0')
        {
            write(sockfd, "X&", 2);
            break;
        }

        /* Add termination character and send message */
        strcat(message, "&");
        
        /* Send message to server*/
        write(sockfd, message, strlen(message));

        /* Read and display server response */
        memset(buffer, 0, BUFFER_SIZE);
        read(sockfd, buffer, BUFFER_SIZE - 1);
        printf("Server response: %s", buffer);
    }

    close(sockfd);
    printf("Client: Disconnected\n");
    return 0;
}
