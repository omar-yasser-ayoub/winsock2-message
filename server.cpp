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
#include <algorithm>

struct Message {
    std::string type;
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

void queueError(Client& client, const std::string& message) {
    client.writeQueue.push({"ERR", "server", client.username, message});
}

void queueInfo(Client& client, const std::string& message) {
    client.writeQueue.push({"OK", "server", client.username, message});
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

    if (InetPtonA(AF_INET, ip, &sockaddress.sin_addr) != 1) {
        fprintf(stderr, "Invalid bind IP address: %s\n", ip);
        closesocket(_socket);
        WSACleanup();
        exit(1);
    }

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

//sends a message through a socket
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

// function to parse incoming packets from users/clients.
void handlePacket(Client& sender, const std::string& line, std::vector<Client>& clients) {
    size_t firstDelimit = line.find('|');

    // find the first delimiter to get the message type, if not found then packet issue
    if (firstDelimit == std::string::npos) {
        printf("Malformed packet from client %s.\n", sender.username.c_str());
        return;
    }

    // extract the type
    std::string type = line.substr(0, firstDelimit);

    if (type == "REG") {

        // get the username
        std::string username = line.substr(firstDelimit + 1);

        // check that it isnt null
        if (username.empty() || username.find('|') != std::string::npos) {
            printf("Invalid username.\n");
            queueError(sender, "Invalid username. It cannot be empty or contain '|'.");
            return;
        }

        if (!sender.username.empty()) {
            queueError(sender, "You are already registered as " + sender.username + ".");
            return;
        }

        // check if username already exists
        for (const Client& c : clients) {
            if (c.username == username) {
                printf("Username already taken.\n");
                queueError(sender, "Username '" + username + "' is already taken.");
                return;
            }
        }

        // assign the username to the user
        sender.username = username;
        printf("%s registered.\n", username.c_str());
        queueInfo(sender, "Registration successful. Welcome, " + username + "!");
        return;
    }

    if (type == "MSG") {

        // get the next delimiter
        size_t secondDelimit = line.find('|', firstDelimit + 1);

        // if none, its a malformed packet
        if (secondDelimit == std::string::npos) {
            printf("Malformed MSG packet.\n");
            return;
        }

        // get the recipient and message
        std::string recipient = line.substr(firstDelimit + 1, secondDelimit - firstDelimit - 1);

        std::string text = line.substr(secondDelimit + 1);

        // if no username, cant send a message because we don't know who its from
        if (sender.username.empty()) {
            printf("Client tried to message before registering.\n");

            queueError(sender, "You must register before sending messages.");
            return;
        }

        // if no recepient or text
        if (recipient.empty() || text.empty()) {
            // theoretically this shouldn't occur as an issue from client side, so only gate against it on server side?

            printf("Empty recipient or text.\n");
            queueError(sender, "Recipient and message cannot be empty.");
            return;
        }

        //sending globally, so push to all clients write queue
        if (recipient == "-1") {
            for (Client& client : clients) {
                client.writeQueue.push({
                    "MSG",
                    sender.username,
                    client.username,
                    text
                });
            }
            return;
        }

        // find the actual person otherwise
        auto target = std::find_if(
            clients.begin(),
            clients.end(),
            [&](const Client& client) {
                return client.username == recipient;
            }
        );

        // if no one was found, recepient not found.
        if (target == clients.end()) {
            printf("Recipient not found: %s\n", recipient.c_str());

            queueError(sender, "Recipient not found: " + recipient);
            return;
        }

        sender.writeQueue.push({
            "PRIV",
            sender.username,
            recipient,
            text
        });

        if (&*target != &sender) {
            target->writeQueue.push({
                "PRIV",
                sender.username,
                recipient,
                text
            });
        }

        return;
    }

    printf("Unknown packet type: %s\n", type.c_str());
}

int main(int argc, char* argv[]) {

    //default port to localhost:3000

    unsigned short port = 3000;
    std::string ip = "127.0.0.1";

    if (argc > 3) {
        fprintf(stderr, "Usage: %s [port] [bind-ip]\n", argv[0]);
        fprintf(stderr, "Example: %s 3000 127.0.0.1\n", argv[0]);
        return 1;
    }

    if (argc >= 2) {
        std::string portText = argv[1];
        size_t consumed = 0;

        try {
            int parsedPort = std::stoi(portText, &consumed);

            if (consumed != portText.size() || parsedPort < 0 || parsedPort > 65535) {
                fprintf(stderr, "Port must be a number between 0 and 65535.\n");
                return 1;
            }

            port = static_cast<unsigned short>(parsedPort);
        }
        catch (...) {
            fprintf(stderr, "Port must be a number between 0 and 65535.\n");
            return 1;
        }
    }

    if (argc >= 3) {
        ip = argv[2];
    }

    initializeWinsock(2,2);

    SOCKET listenerSocket = createSocket(port, ip.c_str());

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

    printf("Server listening on %s:%d\n", ip.c_str(), static_cast<int>(port));

    // main loop polls on read and write sockets to check if there's any work to do/recieve
    while (true) {
        FD_ZERO(&write_sockets);

        for (auto& client : clients) {
            if (!client.writeQueue.empty()) {
                FD_SET(client.socket, &write_sockets);
            }
        }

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

            queueInfo(clients.back(),
                "Welcome to the chat! Use /register <username> to pick a username.");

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
                    client->readBuffer.append(buffer, result);

                    size_t newline;
                    while ((newline = client->readBuffer.find('\n')) != std::string::npos) {
                        std::string line = client->readBuffer.substr(0, newline);
                        client->readBuffer.erase(0, newline + 1);

                        if (!line.empty()) {
                            handlePacket(*client, line, clients);
                        }
                    }
                }
            }

            if (!removeClient && FD_ISSET(client->socket, &write_sockets)) {
                if (!client->writeQueue.empty()) {
                    Message msg = client->writeQueue.front();

                    std::string packet =
                        msg.type + "|" + msg.sender + "|" + msg.message + "\n";

                    if (sendAll(client->socket, packet.data(),
                                static_cast<int>(packet.size()))) {
                        client->writeQueue.pop();
                    }
                    else {
                        removeClient = true;
                    }
                }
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
