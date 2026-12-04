#include <WinSock2.h>
#include <WS2tcpip.h>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <minwindef.h>
#include <sstream>
#include <stdio.h>
#include <string>
#include <thread>
#include <ws2ipdef.h>


SOCKET g_clientSocket { INVALID_SOCKET };

enum PacketType {
    Message,
    Register,

};

std::string packetTypeName(PacketType type) {
    switch (type) {
        case PacketType::Message: return "MSG";
        case PacketType::Register: return "REG";
    }
    return "UNKNOWN";
}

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

void connectToServer(unsigned short int port, PCSTR ip) {
    printf("Connecting to server %s with port %d... \n", ip, port);

    // if there's already a connection open, just close it and reconnect
    if (g_clientSocket != INVALID_SOCKET) {
        // if we're already connected to that server, show a message and return
        sockaddr_in address{};
        int addrl = sizeof(address);
        int getResult = getpeername(g_clientSocket, reinterpret_cast<sockaddr*>(&address), &addrl);

        char currip[INET_ADDRSTRLEN];

        InetNtopA(AF_INET, &address.sin_addr, currip, sizeof(currip));
        unsigned short currport = ntohs(address.sin_port);

        if (strcmp(currip, ip) == 0 && currport == port) {
            printf("Already connected to this IP and port.\n");
            return;
        }

        closesocket(g_clientSocket);
        g_clientSocket = INVALID_SOCKET;
    }

    // create the client socket
    SOCKET _socket = INVALID_SOCKET;
    _socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    // if the socket isn't created successfully, print an error and return
    if (_socket == INVALID_SOCKET) {
        fprintf(stderr, "Error creating socket, try again. \n");
        closesocket(_socket);
        return;
    }

    // create the server address using the port and IP
    sockaddr_in serverAddress {
        .sin_family = AF_INET,
        .sin_port = htons(port),
    };

    if (InetPtonA(AF_INET, ip, &serverAddress.sin_addr) != 1) {
        fprintf(stderr, "Invalid IP address.\n");
        closesocket(_socket);
        return;
    }

    // establish the connection to the server
    int connectResult = connect(_socket, reinterpret_cast<sockaddr*>(&serverAddress), sizeof(serverAddress));

    // if the connection is unsuccessful, print an error and return
    if (connectResult == SOCKET_ERROR) {
        fprintf(stderr, "Connection to server failed, try again. \n");
        closesocket(_socket);
        return;
    }

    g_clientSocket = _socket;
    printf("Connection successful!\n");
}

bool sendAll(SOCKET s, const char * data, int length) {
    int total = 0;

    while (total < length) {
        int sendResult = send(s, data + total, length - total, 0);

        if (sendResult == SOCKET_ERROR || sendResult == 0) {
            fprintf(stderr, "Error while sending message. \n");
            return false;
        }

        total += sendResult;
    }

    return true;
}

bool sendMessage(SOCKET s, const std::string& recipient, const std::string& message) {

    std::string messagedata =  packetTypeName(PacketType::Message) + "|" + recipient + "|" + message + "\n";

    bool sendResult = sendAll(s, messagedata.data(), messagedata.size());

    if (sendResult == false) {
        return false;
    }

    return true;
}

bool registerClient(SOCKET s, const std::string& username) {

    std::string messagedatta =  packetTypeName(PacketType::Register)+ "|" + username + "\n";

    bool sendResult = sendAll(s, messagedatta.data(), messagedatta.size());

    if (sendResult == false) {
        return false;
    }

    return true;
}

void handleServerMessage(const std::string& line) {
    size_t firstDelimit = line.find('|');

    if (firstDelimit == std::string::npos) {
        printf("Server: %s\n", line.c_str());
        return;
    }

    std::string type = line.substr(0, firstDelimit);

    if (type == "MSG" || type == "PRIV") {
        size_t secondDelimit = line.find('|', firstDelimit + 1);

        if (secondDelimit == std::string::npos) {
            printf("Malformed server message.\n");
            return;
        }

        std::string sender =
            line.substr(firstDelimit + 1, secondDelimit - firstDelimit - 1);
        std::string text = line.substr(secondDelimit + 1);

        if (type == "PRIV") {
            printf("[Private] %s: %s\n", sender.c_str(), text.c_str());
        }
        else {
            printf("%s: %s\n", sender.c_str(), text.c_str());
        }

        return;
    }

    if (type == "ERR" || type == "OK") {
        size_t secondDelimit = line.find('|', firstDelimit + 1);

        std::string text = secondDelimit == std::string::npos
            ? line.substr(firstDelimit + 1)
            : line.substr(secondDelimit + 1);

        if (type == "ERR") {
            printf("Server error: %s\n", text.c_str());
        }
        else {
            printf("Server: %s\n", text.c_str());
        }

        return;
    }

    printf("Server: %s\n", line.c_str());
}


int main() {
    printf("Initializing winsock...\n");
    initializeWinsock(2, 2);

    printf("Client launched successfully. \n");

    std::thread inputThread([]() {

        std::string line;
        while (std::getline(std::cin, line)) {

            if (line.empty()) {
                   continue;
            }

            if (line[0] != '/') {
                if (g_clientSocket == INVALID_SOCKET) {
                    printf("Not connected.\n");
                    continue;
                }

                if(!sendMessage(g_clientSocket, "-1", line)) {
                    printf("Failed to send messsage.\n");
                };
                continue;
            }

            std::istringstream stream(line);
            std::string command;

            stream >> command;
            // if it starts with a /, its a command!
            if (command == "/connect") {
                std::string ip;
                std::string portText;

                if (!(stream >> ip >> portText)) {
                    printf("Usage: /connect <ip> <port>\n");
                    continue;
                }

                int tempport {};

                try {
                    tempport = std::stoi(portText);
                }
                catch (...) {
                    printf("Invalid port.\n");
                    continue;
                }

                if (tempport < 0 || tempport > 65535) {
                    printf("Ports must be between 0 and 65535. \n");
                    continue;
                }

                unsigned short port = static_cast<unsigned short>(tempport);

                connectToServer(port, ip.c_str());

                continue;
            }
            else if (command == "/disconnect") {
                if (g_clientSocket == INVALID_SOCKET) {
                    printf("Not connected.\n");
                    continue;
                }
                closesocket(g_clientSocket);
                g_clientSocket = INVALID_SOCKET;
                printf("Disconnected from server. \n");
                continue;
            }
            else if (command == "/register") {

                if (g_clientSocket == INVALID_SOCKET) {
                    printf("Not connected.\n");
                    continue;
                }

                std::string username;

                if (!(stream >> username)) {
                    printf("Usage: /register <username> \n");
                    continue;
                }

                if(!registerClient(g_clientSocket, username)) {
                    printf("Failed to register client. \n");
                };
            }
            else if (command == "/msg") {

                if (g_clientSocket == INVALID_SOCKET) {
                    printf("Not connected.\n");
                    continue;
                }

                std::string recipient;

                if (!(stream >> recipient)) {
                    printf("Usage: /msg <recipient> <message>\n");
                    continue;
                }

                if (recipient.find('|') != std::string::npos) {
                    printf("Recipient cannot contain '|'.\n");
                    continue;
                }

                std::string text;
                std::getline(stream >> std::ws, text);

                if (text.empty()) {
                    printf("Usage: /msg <recipient> <message>\n");
                    continue;
                }

                if(!sendMessage(g_clientSocket, recipient, text)){
                    printf("Failed to send message.\n");
                }
            }
            else if (command == "/help") {
                printf(
                    "Available commands:\n"
                    "  /connect <ip> <port>       Connect to a server\n"
                    "  /disconnect                Disconnect from the current server\n"
                    "  /register <username>       Pick a username (once per connection)\n"
                    "  /msg <username> <message>  Send a private message\n"
                    "  /help                      Show this help\n"
                    "  <message>                  Send a global message to everyone\n"
                );
            }
            else {
                printf("Unknown command, type /help to get a list of commands. \n");
            }
        }
    });

    char recvBuffer[4096];
    std::string inbox;

    while (true) {
        if (g_clientSocket == INVALID_SOCKET) {
            continue;
        }

        int received = recv(g_clientSocket, recvBuffer, sizeof(recvBuffer), 0);

        if (received <= 0) {
            printf("Disconnected from server.\n");
            closesocket(g_clientSocket);
            g_clientSocket = INVALID_SOCKET;
            continue;
        }

        inbox.append(recvBuffer, received);

        size_t newline;
        while ((newline = inbox.find('\n')) != std::string::npos) {
            std::string line = inbox.substr(0, newline);
            inbox.erase(0, newline + 1);

            handleServerMessage(line);
        }
    }
    inputThread.join();
    WSACleanup();
}
