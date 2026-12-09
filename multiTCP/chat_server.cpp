// Compile: g++ chat_server.cpp -o chat_server.exe -lws2_32
// Run:     .\chat_server.exe
#define _WIN32_WINNT 0x0501
#include <iostream>
#include <vector>
#include <string>
#include <algorithm>
#include <cstring>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

using namespace std;

struct ClientInfo {
    SOCKET sock;
    string ip;
    int id;
};

vector<ClientInfo> clients;
CRITICAL_SECTION cs; // Mutex to protect shared client list across threads

void broadcastMessage(const string& msg, SOCKET senderSock) {
    EnterCriticalSection(&cs);
    for (size_t i = 0; i < clients.size(); ++i) {
        if (clients[i].sock != senderSock) {
            send(clients[i].sock, msg.c_str(), static_cast<int>(msg.length()), 0);
        }
    }
    LeaveCriticalSection(&cs);
}

// Worker thread: continuously receives messages from a connected peer
DWORD WINAPI receiveFromPeer(LPVOID param) {
    ClientInfo* info = static_cast<ClientInfo*>(param);
    SOCKET cliSock = info->sock;
    string peerLabel = "Peer_" + to_string(info->id) + " (" + info->ip + ")";
    char buffer[1024];

    while (true) {
        memset(buffer, 0, sizeof(buffer));
        int bytesRecv = recv(cliSock, buffer, sizeof(buffer) - 1, 0);
        if (bytesRecv <= 0) {
            cout << "\n[SERVER] " << peerLabel << " disconnected.\n";
            break;
        }

        string text(buffer);
        if (text == "/exit") {
            cout << "\n[SERVER] " << peerLabel << " left the chat.\n";
            break;
        }

        string formatted = "[" + peerLabel + "]: " + text;
        cout << "\n" << formatted << "\n[Server You]: ";
        cout.flush();

        // Relay message if multiple peers are connected
        broadcastMessage(formatted, cliSock);
    }

    EnterCriticalSection(&cs);
    for (size_t i = 0; i < clients.size(); ++i) {
        if (clients[i].sock == cliSock) {
            clients.erase(clients.begin() + i);
            break;
        }
    }
    LeaveCriticalSection(&cs);

    closesocket(cliSock);
    delete info;
    return 0;
}

// Acceptor thread: accepts multiple concurrent peer connections
DWORD WINAPI acceptClients(LPVOID param) {
    SOCKET serverSock = *static_cast<SOCKET*>(param);
    int nextId = 1;

    while (true) {
        sockaddr_in cliAddr{};
        int cliLen = sizeof(cliAddr);
        SOCKET clientSock = accept(serverSock, (struct sockaddr*)&cliAddr, &cliLen);
        if (clientSock == INVALID_SOCKET) {
            break; // Server socket closed
        }

        ClientInfo* info = new ClientInfo{clientSock, inet_ntoa(cliAddr.sin_addr), nextId++};

        EnterCriticalSection(&cs);
        clients.push_back(*info);
        LeaveCriticalSection(&cs);

        cout << "\n[SERVER] Peer_" << info->id << " connected from " << info->ip
             << "\n[Server You]: ";
        cout.flush();

        HANDLE hThread = CreateThread(nullptr, 0, receiveFromPeer, info, 0, nullptr);
        if (hThread) CloseHandle(hThread);
    }
    return 0;
}

int main() {
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        cout << "WSAStartup failed.\n";
        return 1;
    }

    InitializeCriticalSection(&cs);

    // 1. socket() - Create TCP stream socket
    SOCKET serverSock = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSock == INVALID_SOCKET) {
        cout << "Socket creation failed: " << WSAGetLastError() << "\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in servAddr{};
    servAddr.sin_family = AF_INET;
    servAddr.sin_addr.s_addr = INADDR_ANY;
    servAddr.sin_port = htons(9098);

    // 2. bind()
    if (bind(serverSock, (struct sockaddr*)&servAddr, sizeof(servAddr)) == SOCKET_ERROR) {
        cout << "Bind failed: " << WSAGetLastError() << "\n";
        closesocket(serverSock);
        WSACleanup();
        return 1;
    }

    // 3. listen()
    if (listen(serverSock, 5) == SOCKET_ERROR) {
        cout << "Listen failed: " << WSAGetLastError() << "\n";
        closesocket(serverSock);
        WSACleanup();
        return 1;
    }

    cout << "[CHAT SERVER] Listening on TCP port 9098 (Multithreaded Full-Duplex)...\n";
    cout << "Type messages anytime and press Enter (type /exit to quit):\n";

    // Spawn thread to accept incoming peers while main thread handles user input
    HANDLE hAccept = CreateThread(nullptr, 0, acceptClients, &serverSock, 0, nullptr);

    string line;
    while (true) {
        cout << "[Server You]: ";
        if (!getline(cin, line)) break;
        if (line.empty()) continue;

        if (line == "/exit") {
            broadcastMessage("[Server]: Chat session ended.", INVALID_SOCKET);
            break;
        }

        string outgoing = "[Server]: " + line;
        broadcastMessage(outgoing, INVALID_SOCKET);
    }

    // 4. closesocket() - Clean up all open sockets
    closesocket(serverSock);
    if (hAccept) {
        WaitForSingleObject(hAccept, 500);
        CloseHandle(hAccept);
    }

    EnterCriticalSection(&cs);
    for (size_t i = 0; i < clients.size(); ++i) {
        closesocket(clients[i].sock);
    }
    clients.clear();
    LeaveCriticalSection(&cs);

    DeleteCriticalSection(&cs);
    WSACleanup();
    return 0;
}