//
//  tcp_server.c
//  Lab2
//
//  Created by David Sovann on 13/8/2025.
//


/*
 TCP Server that processes client messages and manages connections
 1 Listens for connections on port 5280
 2 Handles multiple clients concurrently using fork()
 3 Processes messages by converting case:
 - Lowercase letters to Uppercase\
 - Uppercase letters to Lowercase
 - Other characters remain unchanged
 4 Supports connection termination with 'X' command
 5 Uses '&' as message termination character
 Usage: ./tcp_server
 */

#include <stdlib.h>
#include <stdio.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <netdb.h>
#include <ctype.h>

/* Port number for the server is using my last 4 digits student ID */
#define SERVER_PORT 5280

/*BUFFER_SIZE must be > what we expect from clients */
#define BUFFER_SIZE 512
#define TERMINATION_CHAR '&'

void manage_connection(int in, int out);
void handle_sigchld(int signo);
int server_processing(char *instr, char *outstr);

/*
 1 Initialize SIGCHLD handler
 2 Create listening socket
 3 Bind to port and listen
 4 Accept connections in loop
 5 Fork child process per connection
 6 Cleanup resources
 */
int main()
{
    int listen_sock, client_sock; /* listening and client socket descriptors */
    socklen_t client_len; /* Client address length */
    pid_t pid; /* Process ID for forking */
    struct sockaddr_in server, client;  /* Server and Client address structures */
    struct hostent *client_details; /* Client host info */
    struct sigaction cldsig;    /* For SIGCHLD handling */

    printf("Server: Starting up...\n");

    /* Set up SIGCHLD handler to prevent zombies*/
    cldsig.sa_handler = handle_sigchld;
    sigemptyset(&cldsig.sa_mask);
    cldsig.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    sigaction(SIGCHLD, &cldsig, NULL);

    /*Create listening socket, this is where client will connect*/
    listen_sock = socket(PF_INET, SOCK_STREAM, 0);
    if (listen_sock < 0)
    {
        perror("Server: Error creating socket");
        exit(EXIT_FAILURE);
    }

    /* Set up server address structure
     - Use Internet (TCP/IP) address family
     - Listen on all available interfaces (INADDR_ANY)
     - Convert port number to network byte order
     */
    memset(&server, 0, sizeof(server));
    server.sin_family = AF_INET;
    server.sin_addr.s_addr = htonl(INADDR_ANY);
    server.sin_port = htons(SERVER_PORT);

    // Bind socket to  address port above
    if (bind(listen_sock, (struct sockaddr *)&server, sizeof(server)) < 0)
    {
        perror("Server: Error binding socket");
        exit(EXIT_FAILURE);
    }

    // Start listening for connections
    if (listen(listen_sock, 5) < 0)
    {
        perror("Server: Error listening");
        exit(EXIT_FAILURE);
    }

    printf("Server: Ready to accept connections on port %d\n", SERVER_PORT);

    // Server loop running forever accepting and handle the connection
    while (1)
    {
        client_len = sizeof(client);
        
        /* accept() blocks until a client connects */
        client_sock = accept(listen_sock, (struct sockaddr *)&client, &client_len);
        if (client_sock < 0)
        {
            perror("Server: Error accepting connection");
            continue;
        }

        /* Get client and host information for loggin */
        client_details = gethostbyaddr((void *)&client.sin_addr.s_addr, 4, AF_INET);
        if (client_details == NULL)
        {
            perror("Server: Error resolving client address");
            close(client_sock);
            continue;
        }

        printf("Server: Accepted connection from %s on port %d\n",
               client_details->h_name, ntohs(client.sin_port));

        // Fork to handle client
        if ((pid = fork()) == 0)
        {
            // Child process to handle the connection
            close(listen_sock);
            manage_connection(client_sock, client_sock);
            exit(EXIT_SUCCESS);
        }
        else
        {
            // Parent process to continue listening
            close(client_sock);
            printf("Server: Process %d will service this client\n", pid);
        }
    }

    close(listen_sock);
    return 0;
}

/*
 Connection handler implementation
 -in: socket reading from client
 -out: socket writing to client
 Handle all communication for a single client:
 - send welcome message
 - reads message until termination
 - processes message
 - manages connection lifecycle
 */
void manage_connection(int in, int out)
{
    char buffer[BUFFER_SIZE];  /* Input buffer */
    char outbuf[BUFFER_SIZE]; /* Output buffer */
    char prefix[100]; /* For logging (shows PID) */
    int rc, bc; /* Read count, buffer count */
    char hostname[40]; /* Server hostname */

    // Prepare server identification prefix
    gethostname(hostname, sizeof(hostname));
    snprintf(prefix, sizeof(prefix), "Server[%d]: ", getpid());

    // Send welcome message to client
    snprintf(outbuf, sizeof(outbuf),
             "Welcome to Simple Server on %s\n"
             "Send messages ending with '%c' for processing\n"
             "Send 'X' to exit\n", hostname, TERMINATION_CHAR);
    write(out, outbuf, strlen(outbuf));

    //Message processing loop
    while (1)
    {
        bc = 0;
        memset(buffer, 0, sizeof(buffer));

        /*
         Read the message byte by byte until terminator
         TCP guarantees delivery but not that it arrives in one packet
         Using termination character to mark message end
         */
        
        while (bc < BUFFER_SIZE - 1)
        {
            rc = read(in, buffer + bc, 1);
            if (rc <= 0)
            {
                printf("%sClient disconnected\n", prefix);
                close(in);
                exit(EXIT_SUCCESS);
            }

            printf("%sRead character: %c\n", prefix, buffer[bc]);
            bc += rc;

            if (buffer[bc - 1] == TERMINATION_CHAR)
            {
                break; /* Found end of message */
            }
        }

        // Remove termination character if found
        if (bc > 0 && buffer[bc - 1] == TERMINATION_CHAR)
        {
            buffer[bc - 1] = '\0';
        }

        // Check for exit command 'X'
        if (buffer[0] == 'X' && (bc == 2 || (bc == 1 && buffer[0] == 'X')))
        {
            printf("%sClient requested exit\n", prefix);
            close(in);
            exit(EXIT_SUCCESS);
        }

        // Process the message and prepare response
        char processed[BUFFER_SIZE];
        int len = server_processing(buffer, processed);
        
        // Send response back to client
        snprintf(outbuf, sizeof(outbuf),
                 "Processed message (%d chars): %s\n"
                 "Next message (end with '%c'): ", len, processed, TERMINATION_CHAR);
        write(out, outbuf, strlen(outbuf));
    }
}


/*
 Processes input string by converting case:
 -instr: input string to process
 -outstr: Buffer for processed output
 -return: length of processed string
 Case convertion:
 - uppercase to lowercase
 - lowercase to uppercase
 -other chars do not change
 */


int server_processing(char *instr, char *outstr)
{
    int i, len = strlen(instr);
    
    //Conver each character case
    for (i = 0; i < len; i++)
    {
        if (isupper(instr[i]))
        {
            outstr[i] = tolower(instr[i]);
        }
        else if (islower(instr[i]))
        {
            outstr[i] = toupper(instr[i]);
        }
        else
        {
            outstr[i] = instr[i];
        }
    }
    outstr[len] = '\0';
    return len;
}

/*
 Child process cleanup handler to proven zombie
 Provent zombie processes by:
 - Non blocking wait for terminated children
 - Handling multiple SIGCHLD signals
 */
void handle_sigchld(int signo)
{
    /*
     Wait for all dead child processes
     WNOHANG means don't block if no dead children
     */
    while (waitpid(-1, NULL, WNOHANG) > 0);
}
