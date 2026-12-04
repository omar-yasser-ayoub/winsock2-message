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

struct Message {
    std::string sender;
    std::string recepient;
    std::string message;
};

struct Client {
    SOCKET socket;
    std::string username;
    std::queue<Message> writeQueue;
    std::string readBuffer;
};

// Initializes winsock with the provided version
void initializeWinsock(int lobyte, int hibyte) {
    // create WSAData struct and load the winsock DLL
    WSAData wsaData;

    // if the DLL wasn't found, return an error and exit.
    if (WSAStartup(MAKEWORD(lobyte, hibyte), &wsaData) != 0) {
        fprintf(stderr, "WSAStartup failed.\n");
        exit(1);
    }

    // if our requested version wasn't found, print an error and exit
    if (LOBYTE(wsaData.wVersion) != lobyte || HIBYTE(wsaData.wVersion) != hibyte) {
        fprintf(stderr, "Version 2.2 of Winsock is not available.\n");
        WSACleanup();
        exit(2);
    }
}

// Creates and binds a socket with a given port and ip
SOCKET createSocket(unsigned short int port, PCSTR ip) {
    // create a TCP socket (our listener socket)
    SOCKET _socket = INVALID_SOCKET;
    _socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    // if the socket wasn't created, print an error and exit
    if (_socket == INVALID_SOCKET) {
        fprintf(stderr, "Listener socket creation failed.\n");
        WSACleanup();
        exit(1);
    }

    sockaddr_in sockaddress {
        .sin_family = AF_INET,
        .sin_port = htons(port),
    };

    InetPtonA(AF_INET, ip, &sockaddress.sin_addr);

    // bind the sockaddr_in to the socket
    int bindresult = bind(_socket, reinterpret_cast<sockaddr*>(&sockaddress), sizeof(sockaddress));

    // if binding wasnt successful, print and error and exit
    if (bindresult == SOCKET_ERROR){
        fprintf(stderr, "binding failed.\n");
        closesocket(_socket);
        WSACleanup();
        exit(1);
    }

    return _socket;
}

int main() {
    initializeWinsock(2,2);

    SOCKET listenerSocket = createSocket(3000, "127.0.0.1");

    // create a vector of connected clients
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

    // main loop polls on read and write sockets to check if there's any work to do/recieve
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
                char buffer[4096];
                int result = recv(client->socket, buffer, sizeof(buffer), 0);

                // if the connection was closed, remove the socket
                if (result == 0) {
                    printf("Connection with client closed.\n");
                    removeClient = true;
                }
                // if there's a socket error, remove the socket
                else if (result == SOCKET_ERROR) {
                    fprintf(stderr, "recv failed: %d\n", WSAGetLastError());
                    removeClient = true;
                }
                else {
                    client->readBuffer.append(buffer,result);

                    printf("Current Message: %s",client->readBuffer.c_str());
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
