#include <WinSock2.h>
#include <WS2tcpip.h>
#include <cstdio>
#include <inaddr.h>
#include <minwindef.h>
#include <string>
#include <winnt.h>

int main() {
    // create WSAData struct and load the winsock DLL
    WSAData wsaData;

    // if the DLL wasn't found, return an error and exit.
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        fprintf(stderr, "WSAStartup failed.\n");
        exit(1);
    }

    // if our requested version (2.2) wasn't found, print an error and exit
    if (LOBYTE(wsaData.wVersion) != 2 || HIBYTE(wsaData.wVersion) != 2) {
        fprintf(stderr, "Version 2.2 of Winsock is not available.\n");
        WSACleanup();
        exit(2);
    }

    // create a TCP socket
    SOCKET serverSocket = INVALID_SOCKET;
    serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    // if the socket wasn't created, print an error and exit
    if (serverSocket == INVALID_SOCKET) {
        fprintf(stderr, "Socket creation failed.\n");
        WSACleanup();
        exit(1);
    }
    printf("Socket created successfully.\n");

    // create our port, address and sockaddr_in to bind
    unsigned short int port { 3000 };
    PCSTR ip = "127.0.0.1";

    sockaddr_in sockaddress {
        .sin_family = AF_INET,
        .sin_port = htons(port),
    };
    InetPtonA(AF_INET, ip, &sockaddress.sin_addr);

    // bind the sockaddr_in to the socket
    int bindresult = bind(serverSocket, reinterpret_cast<sockaddr*>(&sockaddress), sizeof(sockaddress));

    // if binding wasnt successful, print and error and exit
    if (bindresult == SOCKET_ERROR){
        fprintf(stderr, "binding failed.\n");
        closesocket(serverSocket);
        WSACleanup();
        exit(1);
    }
    printf("Socket binded. \n");

    // listen for connections
    int listenresuult = listen(serverSocket, 1);

    // if listening isnt successful, print an error and return.
    if (listenresuult == SOCKET_ERROR) {
        fprintf(stderr, "Listening failed.\n");
        closesocket(serverSocket);
        WSACleanup();
        exit(1);
    }

    printf("Listening for connections... \n");

    while (true) {
        // if a connection is made, accept it
        SOCKET resultSocket = accept(
            serverSocket,
            NULL,
            NULL
        );

        // if the connection is invalid, exit with an error
        if (resultSocket == INVALID_SOCKET) {
            fprintf(stderr, "Accepting a connection failed.\n");
            closesocket(serverSocket);
            WSACleanup();
            exit(1);
        }

        printf("Connection accepted.\n");

        //send a test packet!
        char message[] = "test";

        int sendResult = send(resultSocket, message, sizeof(message) - 1, 0);

        if (sendResult == SOCKET_ERROR) {
            fprintf(stderr, "error sending message.\n");
            exit(1);
        }
        printf("Message sent.\n");

        closesocket(resultSocket);
    }

    closesocket(serverSocket);
    WSACleanup();
}
