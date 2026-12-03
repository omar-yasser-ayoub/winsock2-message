#include <WinSock2.h>
#include <WS2tcpip.h>
#include <cstdio>
#include <iostream>
#include <minwindef.h>
#include <sstream>
#include <stdio.h>
#include <string>
#include <thread>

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

void connectToServer(SOCKET socket, unsigned short int port, PCSTR ip) {

    printf("Connecting to server %s with port %d... \n", ip, port);

    // create the server address using the port and IP
    sockaddr_in serverAddress {
        .sin_family = AF_INET,
        .sin_port = htons(port),
    };

    InetPtonA(AF_INET, ip, &serverAddress.sin_addr);

    // establish the connection to the server
    int connectResult = connect(socket, reinterpret_cast<sockaddr*>(&serverAddress), sizeof(serverAddress));

    // if the connection is unsuccessful, print an error and return
    if (connectResult == SOCKET_ERROR) {
        fprintf(stderr, "Connection to server failed. \n");
        WSACleanup();
        exit(1);
    }

    printf("Connection successful!\n");
}


int main() {
    printf("Initializing winsock...\n");
    initializeWinsock(2, 2);

    // create the client socket
    SOCKET clientSocket = INVALID_SOCKET;
    clientSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    // if the socket isn't created successfully, print an error and return
    if (clientSocket == INVALID_SOCKET) {
        fprintf(stderr, "Error creating socket. \n");
        WSACleanup();
        exit(1);
    }

    printf("Client launched successfully. \n");

    std::thread inputThread([clientSocket]() {
        std::string command;
        while (true) {
            std::getline(std::cin, command);

            std::istringstream stream(command);

            std::string command;
            stream >> command;
            // if it starts with a /, its a command!
            if (command[0] == '/') {
                std::string arg1;
                std::string arg2;

                stream >> arg1 >> arg2;

                if (command == "/connect") {
                    auto port = static_cast<unsigned short>(std::stoi(arg2));
                    if (port < 0 || port > 65535) {
                        printf("Ports must be between 0 and 65535. \n");
                        continue;
                    }
                    connectToServer(clientSocket, port, arg1.c_str());

                    continue;
                }
                if (command == "/register") {
                    // do something with arg1
                }
                else {
                    printf("Unknown command, type /help to get a list of commands. \n");
                }
            }
            //else, its just a message
            else {
                // do the message sending
            }
        }
    });

    inputThread.join();
    WSACleanup();
}
