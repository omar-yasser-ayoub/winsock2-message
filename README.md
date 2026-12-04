# TCP Messaging Server/Client

This small project was meant to be an experimentation while learning sockets through Winsock2.

It's a messaging application with both a client and a server. The server can be launched without args (defaults to 127.0.0.1:3000) or with args to whatever IP + Port combo.

```text
(server.exe [port] [ip])
```

## Available Commands

- `/connect <ip> <port>`
- `/disconnect`
- `/register <username>`
- `/msg <username> <message>` (for a private DM)
- Or simply typing anything into the console to send a global message

Finally, the user can do `/help` for a list of commands.

## Building

You can build the project with clang:

```sh
clang++ -std=c++20 server.cpp -lws2_32 -o server.exe
clang++ -std=c++20 client.cpp -lws2_32 -o client.exe
```

## Compatibility

Since this uses Winsock2, this is only compatible with windows machines.
