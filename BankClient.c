//CODE OF CLIENT 

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <arpa/inet.h>

#define SERVER_IP "127.0.0.1"
#define SERVER_PORT 12345
#define BUFFER_SIZE 1024

int serverSocket;
pthread_t inputThread, outputThread;

void *readResponses(void *arg) {
    char buffer[BUFFER_SIZE];
    while (1) {
        int bytesRead = read(serverSocket, buffer, BUFFER_SIZE - 1);
        if (bytesRead <= 0) {
            printf("Disconnected from server.\n");
            exit(0);
        }
        buffer[bytesRead] = '\0';
      printf("\n[Server]: %s\n", buffer);
    }
    return NULL;
}
void printMenu();
void *sendCommands(void *arg) {
    char input[BUFFER_SIZE];

    printMenu(); 

    while (1) {
        sleep(2); 
        printf("> ");
        fgets(input, BUFFER_SIZE, stdin);
        input[strcspn(input, "\n")] = 0;
       
        if (strlen(input) == 0) continue;
        write(serverSocket, input, strlen(input));

        if (strcmp(input, "exit") == 0) {
  
            printf("Exiting...\n");
            sleep(1);
            close(serverSocket);
            exit(0);
        }

        system("clear || cls");           
        printMenu();                      
    }
    return NULL;
}
void printMenu() {
    printf("\n--- Bank Command Menu ---\n");
    printf("open <name>         - Open a new account\n");
    printf("start <name>        - Start session with account\n");
    printf("credit <amount>     - Credit amount to account\n");
    printf("debit <amount>      - Debit amount from account\n");
    printf("balance             - Check balance\n");
    printf("vip                 - Upgrade to VIP (₹100 fee)\n");
    printf("bill                - Pay Bill \n");
    printf("log                 - Shows Account History \n");
    printf("finish              - End current session\n");
    printf("exit                - Exit the client\n");
    printf("--------------------------\n");
    
}
int main(int argc, char *argv[]) {
    struct sockaddr_in serverAddr;
    struct in_addr ipBin;
    int udpSocket;
    int retryCount = 0;
    char *ipAddress, *serverIP;

    if (argc != 3) {
        printf("Usage: %s <your-ip-address> <server-ip-address>\n", argv[0]);
        exit(1);
    }

    ipAddress = argv[1];
    serverIP = argv[2];

    // Convert your IP address to binary
    if (inet_pton(AF_INET, ipAddress, &ipBin) <= 0) {
        perror("inet_pton failed for your IP");
        exit(1);
    }

    // Setup server address
    memset(&serverAddr, 0, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(SERVER_PORT);

    if (inet_pton(AF_INET, serverIP, &serverAddr.sin_addr) <= 0) {
        perror("inet_pton failed for server IP");
        exit(1);
    }

    // Create a UDP socket to send the IP
    udpSocket = socket(AF_INET, SOCK_DGRAM, 0);
    if (udpSocket < 0) {
        perror("UDP socket creation failed");
        exit(1);
    }

    // Send your IP address in binary form to server
    if (sendto(udpSocket, &ipBin, sizeof(ipBin), 0, (struct sockaddr *)&serverAddr, sizeof(serverAddr)) < 0) {
        perror("Sendto failed");
        close(udpSocket);
        exit(1);
    }

    close(udpSocket);  // Done with UDP socket

    sleep(1); // <<< Added to ensure server is ready before TCP connect

    // Now try connecting over TCP
    while (retryCount < 5) {
        serverSocket = socket(AF_INET, SOCK_STREAM, 0);
        if (serverSocket < 0) {
            perror("TCP Socket creation failed");
            sleep(3);
            retryCount++;
            continue;
        }

        if (connect(serverSocket, (struct sockaddr *)&serverAddr, sizeof(serverAddr)) == 0) {
            printf("Connected to bank server.\n");
            break;
        } else {
            perror("Connection failed. Retrying...");
            close(serverSocket);
            sleep(3);
            retryCount++;
        }
    }

    if (retryCount == 5) {
        printf("Failed to connect after 5 attempts. Exiting.\n");
        exit(1);
    }

    // Start threads
    pthread_create(&inputThread, NULL, sendCommands, NULL);
    pthread_create(&outputThread, NULL, readResponses, NULL);

    pthread_join(inputThread, NULL);
    pthread_join(outputThread, NULL);

    close(serverSocket);
    return 0;
}
