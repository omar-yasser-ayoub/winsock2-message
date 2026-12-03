#include <WinSock2.h>
#include <WS2tcpip.h>
#include <cstdio>
#include <inaddr.h>
#include <minwindef.h>
#include <queue>
#include <stdio.h>
#include <string>
#include <vector>
#include <winnt.h>

struct Client {
    SOCKET socket;
    std::string username;
};

void initializeWinsock() {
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
}

int main() {
    initializeWinsock();

    // create a TCP socket (our listener socket)
    SOCKET listenerSocket = INVALID_SOCKET;
    listenerSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    // if the socket wasn't created, print an error and exit
    if (listenerSocket == INVALID_SOCKET) {
        fprintf(stderr, "Listener socket creation failed.\n");
        WSACleanup();
        exit(1);
    }

    printf("Listener socket created successfully.\n");

    // create our port, address and sockaddr_in to bind
    unsigned short int port { 3000 };
    PCSTR ip = "127.0.0.1";

    sockaddr_in sockaddress {
        .sin_family = AF_INET,
        .sin_port = htons(port),
    };

    InetPtonA(AF_INET, ip, &sockaddress.sin_addr);

    // bind the sockaddr_in to the socket
    int bindresult = bind(listenerSocket, reinterpret_cast<sockaddr*>(&sockaddress), sizeof(sockaddress));

    // if binding wasnt successful, print and error and exit
    if (bindresult == SOCKET_ERROR){
        fprintf(stderr, "binding failed.\n");
        closesocket(listenerSocket);
        WSACleanup();
        exit(1);
    }
    printf("Socket bound. \n");

    std::vector<Client> clients;

    fd_set current_sockets, read_sockets, write_sockets;

    FD_ZERO(&current_sockets);
    FD_ZERO(&write_sockets);
    FD_SET(listenerSocket, &current_sockets);

    // listen for connections
    int listenresuult = listen(listenerSocket, 1);

    // if listening isnt successful, print an error and return.
    if (listenresuult == SOCKET_ERROR) {
        fprintf(stderr, "Listening failed.\n");
        closesocket(listenerSocket);
        WSACleanup();
        exit(1);
    }

    while (true) {
        read_sockets = current_sockets;

        if (select(0, &read_sockets, &write_sockets, NULL, NULL) < 0) {
            fprintf(stderr, "Select error.\n");
            closesocket(listenerSocket);
            WSACleanup();
            exit(1);
        }

        if (FD_ISSET(listenerSocket, &read_sockets)) {
            // if a connection is made, accept it
            SOCKET resultSocket = accept(
                listenerSocket,
                NULL,
                NULL
            );

            // if the connection is invalid, exit with an error
            if (resultSocket == INVALID_SOCKET) {
                fprintf(stderr, "Accepting a connection failed.\n");
                closesocket(listenerSocket);
                WSACleanup();
                exit(1);
            }

            clients.push_back({
                .socket = resultSocket,
                .username = ""
            });

            // add it to the read set
            FD_SET(resultSocket, &current_sockets);

            printf("New user connected.\n");
        }

        for (auto client = clients.begin(); client != clients.end();) {

            bool removeClient = false;

            if (FD_ISSET(client->socket, &read_sockets)) {
                char buffer[512];
                int result = recv(client->socket, buffer, sizeof(buffer), 0);

                // if the connection was closed, remove the socket
                if (result == 0) {
                    printf("Connection with client closed.\n");
                    removeClient = true;
                }
                // if there's a socket error, remove the socket
                if (result == SOCKET_ERROR) {
                    fprintf(stderr, "recv failed: %d\n", WSAGetLastError());
                    removeClient = true;
                }
            }
            if (FD_ISSET(client->socket, &write_sockets)) {
                //do whatever write thing we want to do here.
            }

            if (removeClient) {
                FD_CLR(client->socket, &current_sockets);
                closesocket(client->socket);
                client = clients.erase(client);
            }
            else {
                ++client;
            }
        }
    }

    closesocket(listenerSocket);
    WSACleanup();
}
