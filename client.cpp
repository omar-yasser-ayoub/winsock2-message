#include <WinSock2.h>
#include <WS2tcpip.h>
#include <cstdio>
#include <minwindef.h>

int main() {

    WSAData wsaData;

    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        fprintf(stderr, "WSAStartup failed.\n");
        exit(1);
    }

    if (LOBYTE(wsaData.wVersion) != 2 || HIBYTE(wsaData.wVersion) != 2) {
        fprintf(stderr, "Version 2.2 of Winsock is not available.\n");
        WSACleanup();
        exit(2);
    }

    // create the client socket
    SOCKET clientSocket = INVALID_SOCKET;
    clientSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    // if the socket isn't created successfully, print an error and return
    if (clientSocket == INVALID_SOCKET) {
        fprintf(stderr, "Error creating socket. \n");
        WSACleanup();
        exit(1);
    }

    printf("Socket created successfully.\n");

    // server port and ip and address
    unsigned short int port { 3000 };
    PCSTR ip = "127.0.0.1";

    sockaddr_in serverAddress {
        .sin_family = AF_INET,
        .sin_port = htons(port),
    };

    InetPtonA(AF_INET, ip, &serverAddress.sin_addr);

    while (true) {
        // establish the connection to the server
        int connectResult = connect(clientSocket, reinterpret_cast<sockaddr*>(&serverAddress), sizeof(serverAddress));

        // if the connection is unsuccessful, print an error and return
        if (connectResult == SOCKET_ERROR) {
            fprintf(stderr, "Connection to server failed. \n");
            WSACleanup();
            exit(1);
        }

        printf("Connected successfully. \n");

        char buffer[512];

        int receiveResult = recv(clientSocket, buffer, sizeof(buffer), 0);

        if (receiveResult > 0) {
            printf("Received: %.*s\n", receiveResult, buffer);
        } else if (receiveResult == 0) {
            printf("Server closed the connection.\n");
        } else {
            fprintf(stderr, "recv failed: %d\n", WSAGetLastError());
        }

        WSACleanup();
    }

}
